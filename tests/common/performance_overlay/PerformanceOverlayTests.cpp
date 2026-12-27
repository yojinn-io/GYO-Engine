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
#include "engine/os/OSError.hpp"
#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/performance_overlay_render/PerformanceOverlayRenderModule.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/text/FontLoader.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/ui/UiDocumentLoader.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/ui_render/UiRenderModule.hpp"
#include "engine/window/WindowModule.hpp"
#include "engine/world_performance_overlay/WorldPerformanceOverlayModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_render/WorldRenderModule.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"
#include "engine/world_ui/WorldUiModule.hpp"
#include "engine/world_picking/WorldPickingModule.hpp"

namespace A = GYO::Engine::Asset;
namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace OS = GYO::Engine::OS;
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
// The author's documents (content/*.ui.json): the frame rate, lines of a label only and the graph moved; no graph; no
// graph_bad; not one.
constexpr const char* kDocument = "test.performance_overlay.document";
constexpr const char* kNoGraph = "test.performance_overlay.no_graph";
constexpr const char* kNoBad = "test.performance_overlay.no_bad";
constexpr const char* kNotDocument = "test.performance_overlay.not_document";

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
    Add<GYO::Engine::WorldPicking::WorldPickingModule>(units, "world_picking", {"input", "world_asset"});
    Add<GYO::Engine::WorldUi::WorldUiModule>(units, "world_ui", {"ui", "input", "window", "camera", "world_asset", "world_picking"});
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
    std::optional<PO::PerformanceOverlayOptions> options = PO::PerformanceOverlayOptions{.visible = true, .font = kFont, .document = {}};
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
    game.units = {"entity_ids", "world_time", "world_asset", "transform", "camera", "input", "window", "world_picking", "world_ui",
                  "world_render"};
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
    REQUIRE(static_cast<bool>(registry->Register<Ui::UiDocumentLoader>()));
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

// A binding's value as the root has it; none: the binding is not written.
const Ui::UiBindingValue* Binding(K::World& w, const std::string& id) { return w.Get<Ui::UiBindings>(OverlayRoot(w))->Find(id); }
std::string Text(K::World& w, const std::string& id) {
    const Ui::UiBindingValue* value = Binding(w, id);
    REQUIRE_MESSAGE(value != nullptr, id);
    return std::get<std::string>(*value);
}
// The numbers, as one line to compare.
std::string Numbers(K::World& w) { return Text(w, "fps") + " | " + Text(w, "frame") + " | " + Text(w, "max"); }

std::vector<PO::PerformanceOverlayLine> Lines(K::World& w) {
    const Ui::UiBindingValue* value = Binding(w, "lines");
    REQUIRE(value != nullptr);
    std::vector<PO::PerformanceOverlayLine> lines;
    for (const Ui::UiListItem& item : std::get<Ui::UiList>(*value).items) {
        lines.push_back({std::get<std::string>(item.fields.at("label")), std::get<std::string>(item.fields.at("value"))});
    }
    return lines;
}

// The document the root shows: the engine's (held) or the author's (an asset).
const Ui::UiDocument& ShownDocument(K::World& w) {
    const auto* held = std::get_if<std::shared_ptr<const Ui::UiDocument>>(&RootOf(w).document);
    REQUIRE_MESSAGE(held != nullptr, "the engine's document is held");
    return **held;
}
bool HasElementIn(const std::vector<Ui::UiElement>& elements, const std::string& id) {
    return std::any_of(elements.begin(), elements.end(),
                       [&](const Ui::UiElement& e) { return e.id == id || HasElementIn(e.children, id); });
}

PO::PerformanceOverlayConfig& Config(K::World& w) { return *w.ResourceMut<PO::PerformanceOverlayConfig>(); }
const PO::FrameIntervals& History(K::World& w) { return w.Resource<PO::PerformanceOverlayHistory>()->intervals; }

void SetFrame(K::World& w, const WT::Nanoseconds frame) { w.SetResource(WT::TimeSampling{frame, WT::SamplingMode::ManualDelta}); }

// The place in the frame's passes of the overlay's graph pass (the 2D pass with a view of its own, the viewport's
// pixels) and of the UI's pass (the 2D pass without one); none: seen.size().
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

// The quads of the graph pass: one bar per interval, then the target line (the last).
struct Bar {
    float x = 0.0F;
    float top = 0.0F;
    float height = 0.0F;
    R::Color8 colour{};
};
std::vector<Bar> Quads(const R::Pass2D& pass) {
    std::vector<Bar> quads;
    for (std::size_t v = 0; v + 3 < pass.vertices.size(); v += 4) {
        quads.push_back({pass.vertices[v].position.x, pass.vertices[v].position.y,
                         pass.vertices[v + 2].position.y - pass.vertices[v].position.y, pass.vertices[v].color});
    }
    return quads;
}
std::vector<Bar> Bars(const R::Pass2D& pass) {
    std::vector<Bar> bars = Quads(pass);
    REQUIRE_MESSAGE(!bars.empty(), "the target line");
    bars.pop_back();
    return bars;
}
// The engine document's colours of the graph (data/performance_overlay.ui.json), as the pass gives them.
constexpr R::Color8 kGood{0x4C, 0x8D, 0xFF, 0xFF};
constexpr R::Color8 kWarn{0xFF, 0x9F, 0x0A, 0xFF};
constexpr R::Color8 kBad{0xFF, 0x45, 0x3A, 0xFF};
bool Same(const R::Color8 a, const R::Color8 b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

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
    CHECK_MESSAGE(root.canvas == "overlay", "[rs-canvas] " << root.canvas);
    // 25 ms is slower than the target (1 / 60 s with its slack) and faster than the slowest (1 / 30 s): warn.
    CHECK_MESSAGE(Numbers(Game(*p)) == "40.0 | 25.0 ms | 25.0 ms", "[po-numbers] " << Numbers(Game(*p)));
    for (const char* level : {"frame_level", "max_level"}) {
        CHECK_MESSAGE(Text(Game(*p), level) == "warn", "[rs-level] " << level << " " << Text(Game(*p), level));
    }
    // What the OS gives, in MiB (the platform's own figure is the OS tests').
    const std::string memory = Text(Game(*p), "memory");
    CHECK_MESSAGE(memory.size() > 4, "[rs-memory] " << memory);
    CHECK_MESSAGE(memory.ends_with(" MiB"), "[rs-memory] " << memory);
    CHECK_MESSAGE(!Game(*p).Resource<PO::PerformanceOverlayFailure>()->memory.has_value(), "[rs-memory-ok] read: no failure");
    const Ui::UiRootState* state = Game(*p).Get<Ui::UiRootState>(OverlayRoot(Game(*p)));
    REQUIRE(state != nullptr);
    CHECK_MESSAGE(!state->failure.has_value(), "the document lays out: " << (state->failure ? state->failure->message : std::string()));
    CHECK(state->camera == std::optional<K::EntityId>(kCamera));
}

TEST_CASE("performance_overlay: the engine's document keeps the contract: the canvas, every binding, the graph and its colours") {
    auto p = Make();
    Frames(*p, 3);
    const Ui::UiDocument& document = ShownDocument(Game(*p));
    const auto canvas = std::find_if(document.canvases.begin(), document.canvases.end(), [](const Ui::UiCanvas& c) { return c.id == PO::kCanvas; });
    REQUIRE_MESSAGE(canvas != document.canvases.end(), "[rs-doc-canvas]");
    CHECK_MESSAGE(HasElementIn(canvas->children, PO::kGraphElement), "[rs-doc-graph]");
    const auto declared = [&](const std::string& id) {
        return std::find_if(document.bindings.begin(), document.bindings.end(), [&](const Ui::UiBindingDeclaration& b) { return b.id == id; });
    };
    for (const char* id : {"fps", "frame", "max", "memory"}) {
        const auto binding = declared(id);
        REQUIRE_MESSAGE(binding != document.bindings.end(), "[rs-doc-bindings] " << id);
        CHECK(binding->type == Ui::UiBindingType::String);
    }
    for (const char* id : {"frame_level", "max_level"}) {
        const auto binding = declared(id);
        REQUIRE_MESSAGE(binding != document.bindings.end(), "[rs-doc-bindings] " << id);
        CHECK(binding->type == Ui::UiBindingType::Enum);
        CHECK(binding->enumValues == std::vector<std::string>{"good", "warn", "bad"});
    }
    const auto lines = declared("lines");
    REQUIRE_MESSAGE(lines != document.bindings.end(), "[rs-doc-bindings] lines");
    CHECK(lines->itemFields.contains("label"));
    CHECK(lines->itemFields.contains("value"));
    for (const char* colour : PO::kGraphColours) CHECK_MESSAGE(document.colors.contains(colour), "[rs-doc-colours] " << colour);
    CHECK(Game(*p).Resource<PO::PerformanceOverlayFailure>()->missingColours.empty());
}

TEST_CASE("performance_overlay: a frame is good at the target with its slack, bad slower than the slowest, warn between") {
    const double target = 1.0 / 60.0;
    const double slowest = 1.0 / 30.0;
    CHECK_MESSAGE(PO::FrameLevelOf(0.001, target, slowest) == PO::FrameLevel::Good, "[rs-level-good]");
    CHECK_MESSAGE(PO::FrameLevelOf(target * PO::kTargetSlack, target, slowest) == PO::FrameLevel::Good, "[rs-level-slack] at the slack");
    CHECK_MESSAGE(PO::FrameLevelOf(target * PO::kTargetSlack * 1.001, target, slowest) == PO::FrameLevel::Warn, "[rs-level-slack] past it");
    CHECK_MESSAGE(PO::FrameLevelOf(slowest, target, slowest) == PO::FrameLevel::Warn, "[rs-level-bad] at the slowest");
    CHECK_MESSAGE(PO::FrameLevelOf(slowest * 1.001, target, slowest) == PO::FrameLevel::Bad, "[rs-level-bad] past it");
    CHECK(std::string(PO::FrameLevelName(PO::FrameLevel::Good)) == "good");
    CHECK(std::string(PO::FrameLevelName(PO::FrameLevel::Warn)) == "warn");
    CHECK(std::string(PO::FrameLevelName(PO::FrameLevel::Bad)) == "bad");

    // Five 10 ms frames and one of 40 ms: the mean (15 ms) is good, the max bad; the frame rate goes with the mean.
    Setup setup;
    setup.frame = 10 * kMs;
    auto p = Make(setup);
    // Written every frame.
    Config(Game(*p)).refreshNanoseconds = 1;
    Frames(*p, 5);
    SetFrame(Game(*p), 40 * kMs);
    Frames(*p);
    CHECK_MESSAGE(Numbers(Game(*p)) == "66.7 | 15.0 ms | 40.0 ms", "[po-numbers] " << Numbers(Game(*p)));
    CHECK_MESSAGE(Text(Game(*p), "frame_level") == "good", "[rs-level-mean] " << Text(Game(*p), "frame_level"));
    CHECK_MESSAGE(Text(Game(*p), "max_level") == "bad", "[rs-level-max] " << Text(Game(*p), "max_level"));
    // The author's target: at 100 fps 15 ms is no longer good.
    Config(Game(*p)).targetFps = 100.0;
    SetFrame(Game(*p), 15 * kMs);
    Frames(*p, 10);
    CHECK_MESSAGE(Text(Game(*p), "frame_level") == "warn", "[rs-level-config] " << Text(Game(*p), "frame_level"));
}

TEST_CASE("performance_overlay: the numbers are written every refresh interval of real time, and at once when it is shown again") {
    auto p = Make();
    Frames(*p, 6);
    Config(Game(*p)).visible = false;
    Frames(*p);
    Config(Game(*p)).visible = true;
    SetFrame(Game(*p), 50 * kMs);
    Frames(*p);
    const std::string shownAgain = Numbers(Game(*p));
    CHECK_MESSAGE(shownAgain != "40.0 | 25.0 ms | 25.0 ms", "[po-write-on-show] written as it is shown: " << shownAgain);
    Frames(*p);
    CHECK_MESSAGE(Numbers(Game(*p)) == shownAgain, "[po-refresh-wait] 50 ms after: not yet");
    Frames(*p);
    const std::string refreshed = Numbers(Game(*p));
    CHECK_MESSAGE(refreshed != shownAgain, "[po-refresh] 100 ms after: written again");
    // The author's interval: every frame.
    Config(Game(*p)).refreshNanoseconds = 50 * kMs;
    Frames(*p);
    CHECK_MESSAGE(Numbers(Game(*p)) != refreshed, "[po-refresh-config] the config's interval");
}

// The OS reads the memory on every platform tested; a failure told before (a query that failed and works again) is no
// longer so once it is read.
TEST_CASE("performance_overlay: a memory failure told before is gone once the memory is read again") {
    auto p = Make();
    Frames(*p, 2);
    Game(*p).ResourceMut<PO::PerformanceOverlayFailure>()->memory =
        OS::OSError::Make(OS::OSErrorCode::IOFailed, "the process's memory could not be read");
    // 25 ms frames: the next refresh (100 ms) reads it again.
    Frames(*p, 5);
    CHECK_MESSAGE(!Game(*p).Resource<PO::PerformanceOverlayFailure>()->memory.has_value(), "[rs-memory-cleared]");
    CHECK(Text(Game(*p), "memory").ends_with(" MiB"));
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

TEST_CASE("performance_overlay: the author's lines go to the document, every one, a label and its value") {
    auto p = Make();
    PO::PerformanceOverlayLines given;
    for (int i = 0; i < 10; ++i) given.lines.push_back({"label " + std::to_string(i), i == 9 ? std::string() : "value " + std::to_string(i)});
    Game(*p).SetResource(given);
    Frames(*p, 5);
    const std::vector<PO::PerformanceOverlayLine> lines = Lines(Game(*p));
    CHECK_MESSAGE(lines == given.lines, "[po-lines] " << lines.size());
    const Ui::UiRootState* state = Game(*p).Get<Ui::UiRootState>(OverlayRoot(Game(*p)));
    REQUIRE(state != nullptr);
    CHECK_MESSAGE(!state->failure.has_value(), "the document takes more lines than it shows: "
                                                   << (state->failure ? state->failure->message : std::string()));
}

TEST_CASE("performance_overlay: a line wider than the box is cut to fit it and ends with an ellipsis") {
    auto p = Make();
    PO::PerformanceOverlayLines given;
    // A GPU name with no value takes the whole row (the line object_fps_pvp gives it).
    given.lines.push_back({"NVIDIA GeForce RTX 4070 Laptop GPU with a name far too long for the overlay's box", ""});
    Game(*p).SetResource(given);
    Frames(*p, 5);
    K::World& w = Game(*p);
    const K::EntityId root = OverlayRoot(w);
    const Ui::UiRootState* state = w.Get<Ui::UiRootState>(root);
    REQUIRE(state != nullptr);
    REQUIRE(state->shown);
    // The first row's label where world_ui laid it out (its element entity's UiComputedNode).
    std::optional<GYO::Engine::Math::Rect> bounds;
    for (const K::EntityId id : w.Entities()) {
        const Ui::UiNode* node = w.Get<Ui::UiNode>(id);
        const Ui::UiComputedNode* computed = w.Get<Ui::UiComputedNode>(id);
        if (node == nullptr || computed == nullptr || node->root != root || !computed->shown) continue;
        if (node->element->id == "line_label" && node->listItem == std::size_t{0}) bounds = computed->boundsPixels;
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

TEST_CASE("performance_overlay: on a viewport taller than 16:9 its box is in the corner of the viewport, the graph in it") {
    auto p = Make();
    K::World& w = Game(*p);
    w.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1600, 1000}, 1.0F});
    Frames(*p, 5);
    const Ui::UiRootState* state = w.Get<Ui::UiRootState>(OverlayRoot(w));
    REQUIRE(state != nullptr);
    REQUIRE(state->shown);
    const std::optional<K::EntityId> box = state->Node("box");
    REQUIRE(box.has_value());
    const GYO::Engine::Math::Rect bounds = w.Get<Ui::UiComputedNode>(*box)->boundsPixels;
    // 8 design units from the top and from the right, at 1.25 pixels a unit.
    CHECK_MESSAGE(bounds.y == doctest::Approx(10.0), "[po-expand-top] " << bounds.y);
    CHECK_MESSAGE(1600.0F - (bounds.x + bounds.width) == doctest::Approx(10.0), "[po-expand-top] " << bounds.x + bounds.width);
    CHECK_MESSAGE(bounds.width == doctest::Approx(240.0 * 1.25), "[po-expand-top] as large as on 16:9");
    const PO::PerformanceOverlayGraph& graph = *w.Resource<PO::PerformanceOverlayGraph>();
    REQUIRE(graph.shown);
    CHECK_MESSAGE(graph.area.x == doctest::Approx(bounds.x + 6.0 * 1.25), "[po-expand-top] the graph " << graph.area.x);
    CHECK_MESSAGE(graph.area.y == doctest::Approx(bounds.y + 63.0 * 1.25), "[po-expand-top] the graph " << graph.area.y);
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

TEST_CASE("performance_overlay_render: one bar per interval over the document's graph, as high and coloured as it is slow, and the target") {
    Setup setup;
    setup.frame = 5 * kMs;
    auto p = Make(setup);
    Frames(*p, 3);
    // Halfway between the scale's fastest (1 / (60 * 1.2) s) and slowest (1 / 30 s) on a log2 scale (their geometric
    // mean, 21.5 ms): half the band.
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
    // The engine's "graph" element as laid out: the box 8 design units from the top right of 1280 x 720, the graph 6
    // in and 63 down, 228 x 40; at 1600 x 900, 1.25 pixels a unit.
    CHECK_MESSAGE(graph.area.x == doctest::Approx((1280.0 - 8.0 - 240.0 + 6.0) * 1.25), "[rs-graph-area] " << graph.area.x);
    CHECK_MESSAGE(graph.area.y == doctest::Approx((8.0 + 63.0) * 1.25), "[rs-graph-area] " << graph.area.y);
    CHECK_MESSAGE(graph.area.width == doctest::Approx(228.0 * 1.25), "[rs-graph-area] " << graph.area.width);
    CHECK_MESSAGE(graph.area.height == doctest::Approx(40.0 * 1.25), "[rs-graph-area] " << graph.area.height);
    REQUIRE(pass->view.has_value());
    CHECK_MESSAGE(pass->view->width == 1600.0F, "[rs-graph-pixels] the view is the viewport's pixels");
    CHECK(pass->view->height == 900.0F);
    const std::vector<Bar> bars = Bars(*pass);
    REQUIRE_MESSAGE(bars.size() == graph.intervals.Size(), "[po-graph-bars] one bar per interval: " << bars.size());
    REQUIRE(bars.size() == 5);
    // 5 ms is faster than the scale's fastest (13.9 ms): the least height; 40 ms is slower than its slowest: the band.
    CHECK_MESSAGE(bars.front().height == doctest::Approx(PO::kLeastBarHeight), "[po-graph-height] " << bars.front().height);
    CHECK_MESSAGE(bars.back().height == doctest::Approx(graph.area.height), "[po-graph-height] " << bars.back().height);
    CHECK_MESSAGE(bars[3].height == doctest::Approx(graph.area.height / 2.0F).epsilon(0.01), "[po-graph-height] log2: " << bars[3].height);
    CHECK_MESSAGE(bars.back().top == doctest::Approx(graph.area.y), "[rs-graph-area] bars stand on the area's bottom");
    // The newest on the right, at the area's right edge.
    const float barWidth = graph.area.width / static_cast<float>(PO::kHistoryFrames);
    CHECK_MESSAGE(bars.back().x == doctest::Approx(graph.area.x + graph.area.width - barWidth), "[rs-graph-area] " << bars.back().x);
    // Each by its level, in the document's colours.
    CHECK_MESSAGE(Same(bars.front().colour, kGood), "[rs-graph-colour] a fast frame is good");
    CHECK_MESSAGE(Same(bars[3].colour, kWarn), "[rs-graph-colour] 21.5 ms is warn");
    CHECK_MESSAGE(Same(bars.back().colour, kBad), "[rs-graph-colour] 40 ms is bad");
    // The target line: across the area at 1 / 60 s on the scale, in graph_target (#FFFFFF80), over the bars.
    const Bar line = Quads(*pass).back();
    const double share = std::log2(72.0 / 60.0) / std::log2(72.0 / 30.0);
    CHECK_MESSAGE(line.top + line.height / 2.0F == doctest::Approx(graph.area.y + graph.area.height - share * graph.area.height),
                  "[rs-graph-target] " << line.top);
    CHECK_MESSAGE(line.x == doctest::Approx(graph.area.x), "[rs-graph-target] across the area");
    CHECK_MESSAGE(Same(line.colour, R::Color8{0xFF, 0xFF, 0xFF, 0x80}), "[rs-graph-target] graph_target");
    // The author's scale: 10 fps at the slowest, 40 ms is no longer the whole band, and no longer bad.
    const float band = graph.area.height;
    Config(Game(*p)).minFps = 10.0;
    Frames(*p);
    REQUIRE(GraphPass() != nullptr);
    CHECK_MESSAGE(Bars(*GraphPass()).back().height < band * 0.9F, "[po-graph-scale] " << Bars(*GraphPass()).back().height);
    CHECK_MESSAGE(Same(Bars(*GraphPass()).back().colour, kWarn), "[rs-graph-colour] the config's slowest");
    // The author's target: at 20 fps, 40 ms is good and the line is at 1 / 20 s on the scale from 1 / 24 s to 1 / 10 s.
    Config(Game(*p)).targetFps = 20.0;
    Frames(*p);
    REQUIRE(GraphPass() != nullptr);
    const PO::PerformanceOverlayGraph& slower = *Game(*p).Resource<PO::PerformanceOverlayGraph>();
    CHECK_MESSAGE(Same(Bars(*GraphPass()).back().colour, kGood), "[rs-graph-target-config] 40 ms against 20 fps");
    const Bar moved = Quads(*GraphPass()).back();
    const double movedShare = std::log2(24.0 / 20.0) / std::log2(24.0 / 10.0);
    CHECK_MESSAGE(moved.top + moved.height / 2.0F == doctest::Approx(slower.area.y + slower.area.height - movedShare * slower.area.height),
                  "[rs-graph-target-config] " << moved.top);
}

TEST_CASE("performance_overlay: the author's document in place of the engine's: its fonts, its lines' fields, its graph, its colours") {
    // No font: the author's document names its own, and world_ui loads it.
    Setup setup;
    setup.options->document = kDocument;
    setup.options->font.clear();
    auto p = Make(setup);
    PO::PerformanceOverlayLines given;
    given.lines = {{"GPU", "name"}, {"Window", "size"}};
    Game(*p).SetResource(given);
    Frames(*p, 4);
    REQUIRE_MESSAGE(OverlayRoots(Game(*p)).size() == 1, "[rs-author-root] shown with no font of the engine's document");
    CHECK_MESSAGE(std::holds_alternative<A::Handle<Ui::UiAsset>>(RootOf(Game(*p)).document), "[rs-author-doc] the author's asset is shown");
    CHECK_MESSAGE(Text(Game(*p), "fps") == "40.0", "[rs-author-doc] " << Text(Game(*p), "fps"));
    // Its lines' items declare a label only: each item has the label and no other field, as world_ui takes it.
    const Ui::UiBindingValue* lines = Binding(Game(*p), "lines");
    REQUIRE(lines != nullptr);
    const Ui::UiList& items = std::get<Ui::UiList>(*lines);
    REQUIRE(items.items.size() == 2);
    CHECK_MESSAGE(items.items[0].fields.size() == 1, "[rs-author-lines] " << items.items[0].fields.size());
    CHECK(std::get<std::string>(items.items[0].fields.at("label")) == "GPU");
    const Ui::UiRootState* state = Game(*p).Get<Ui::UiRootState>(OverlayRoot(Game(*p)));
    REQUIRE(state != nullptr);
    CHECK_MESSAGE(!state->failure.has_value(), "[rs-author-lines] " << (state->failure ? state->failure->message : std::string()));
    CHECK_MESSAGE(state->skipped.empty(), "[rs-author-lines] the lines are laid out: " << state->skipped.size() << " left out");
    CHECK_MESSAGE(!Game(*p).Resource<PO::PerformanceOverlayFailure>()->asset.has_value(), "[rs-author-root] no font asked for");
    // Its "graph" at (100, 200), 300 x 50 design units of 1280 x 720, at 1.25 pixels a unit.
    const PO::PerformanceOverlayGraph& graph = *Game(*p).Resource<PO::PerformanceOverlayGraph>();
    REQUIRE_MESSAGE(graph.shown, "[rs-author-graph]");
    CHECK_MESSAGE(graph.area.x == doctest::Approx(125.0), "[rs-author-graph] " << graph.area.x);
    CHECK_MESSAGE(graph.area.y == doctest::Approx(250.0), "[rs-author-graph] " << graph.area.y);
    CHECK_MESSAGE(graph.area.width == doctest::Approx(375.0), "[rs-author-graph] " << graph.area.width);
    CHECK_MESSAGE(graph.area.height == doctest::Approx(62.5), "[rs-author-graph] " << graph.area.height);
    REQUIRE(GraphPass() != nullptr);
    // 25 ms is warn: the author's graph_warn, #FFFF00.
    CHECK_MESSAGE(Same(Bars(*GraphPass()).back().colour, R::Color8{0xFF, 0xFF, 0x00, 0xFF}), "[rs-author-colours]");
    CHECK(Game(*p).Resource<PO::PerformanceOverlayFailure>()->missingColours.empty());
    CHECK_MESSAGE(!Game(*p).Resource<PO::PerformanceOverlayFailure>()->asset.has_value(), "[rs-author-ok]");
}

TEST_CASE("performance_overlay: an author's document without a graph shows no graph; one lacking a graph colour tells which") {
    {
        Setup setup;
        setup.options->document = kNoGraph;
        auto p = Make(setup);
        Frames(*p, 4);
        CHECK_MESSAGE(OverlayRoots(Game(*p)).size() == 1, "[rs-no-graph] the rest is shown");
        CHECK_MESSAGE(!Game(*p).Resource<PO::PerformanceOverlayGraph>()->shown, "[rs-no-graph]");
        CHECK_MESSAGE(GraphPass() == nullptr, "[rs-no-graph]");
        CHECK_MESSAGE(Game(*p).Resource<PO::PerformanceOverlayFailure>()->missingColours.empty(), "[rs-no-graph] no graph asks no colour");
    }
    Setup setup;
    setup.options->document = kNoBad;
    auto p = Make(setup);
    Frames(*p, 4);
    CHECK_MESSAGE(OverlayRoots(Game(*p)).size() == 1, "[rs-missing-colour] the rest is shown");
    CHECK_MESSAGE(Game(*p).Resource<PO::PerformanceOverlayFailure>()->missingColours == std::vector<std::string>{"graph_bad"},
                  "[rs-missing-colour] graph_bad told");
    CHECK_MESSAGE(!Game(*p).Resource<PO::PerformanceOverlayGraph>()->shown, "[rs-missing-colour] no graph");
    CHECK_MESSAGE(GraphPass() == nullptr, "[rs-missing-colour] no graph");
    // Hidden, nothing is shown that lacks a colour.
    Config(Game(*p)).visible = false;
    Frames(*p, 2);
    CHECK_MESSAGE(Game(*p).Resource<PO::PerformanceOverlayFailure>()->missingColours.empty(), "[rs-missing-colour-cleared] while hidden");
}

TEST_CASE("performance_overlay: a font or document asset refused or that does not load is told, which and why, and nothing is shown") {
    // An id the catalog does not have (refused at the request), and an asset that is not one (failed to load): a font
    // for the engine's document, the author's document.
    struct Case {
        const char* font;
        const char* document;
        const char* told;
    };
    for (const Case c : {Case{"test.performance_overlay.none", "", "test.performance_overlay.none"}, Case{kNotFont, "", kNotFont},
                         Case{kFont, "test.performance_overlay.none", "test.performance_overlay.none"}, Case{kFont, kNotDocument, kNotDocument}}) {
        CAPTURE(c.told);
        Setup setup;
        setup.options->font = c.font;
        setup.options->document = c.document;
        auto p = Make(setup);
        Frames(*p, 4);
        const auto& told = Game(*p).Resource<PO::PerformanceOverlayFailure>()->asset;
        REQUIRE_MESSAGE(told.has_value(), "[po-asset-failed] PerformanceOverlayFailure::asset");
        CHECK_MESSAGE(GYO::Engine::Base::Describe(*told).find(c.told) != std::string::npos, "[po-asset-failed] " << GYO::Engine::Base::Describe(*told));
        CHECK_MESSAGE(OverlayRoots(Game(*p)).empty(), "[po-asset-failed] no root");
        CHECK(GraphPass() == nullptr);
        CHECK(History(Game(*p)).Size() == 4);
    }
    auto p = Make();
    Frames(*p, 3);
    CHECK_MESSAGE(!Game(*p).Resource<PO::PerformanceOverlayFailure>()->asset.has_value(), "[po-asset-ok]");
    // Carried by the executable, listed by no World: no options is no error.
    Setup unlisted;
    unlisted.listed = false;
    unlisted.options.reset();
    auto built = O::Product::Build(Describe(unlisted), Units());
    CHECK_MESSAGE(static_cast<bool>(built), "[po-unlisted] " << (built ? std::string() : built.error().detail));
}
