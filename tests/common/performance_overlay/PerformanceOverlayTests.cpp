// world_performance_overlay and performance_overlay_render (docs/architecture/target/v2/performance-overlay.zh-Hant.md): from
// outside, what the source World's overlay root shows and what the World that draws is asked to draw. A recorder in
// render_world's Submit stage stands where sdl_gpu's GPUSubmit stands. Tags "[po-...]" are the mutants' expectations.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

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

#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/performance_overlay_render/PerformanceOverlayRenderModule.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/window/WindowModule.hpp"
#include "engine/world_performance_overlay/WorldPerformanceOverlayModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"
#include "engine/world_ui/WorldUiModule.hpp"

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
namespace WT = GYO::Engine::WorldTime;

namespace {

constexpr WT::Nanoseconds kMs = 1'000'000;
constexpr K::EntityId kCamera = 1;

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
    Add<GYO::Engine::WorldAsset::WorldAssetModule>(units, "world_asset");
    Add<T::TransformModule>(units, "transform");
    Add<C::CameraModule>(units, "camera", {"transform"});
    Add<GYO::Engine::Input::InputModule>(units, "input");
    Add<GYO::Engine::Window::WindowModule>(units, "window");
    Add<GYO::Engine::WorldUi::WorldUiModule>(units, "world_ui", {"ui", "input", "window", "camera", "world_asset"});
    Add<RW::RenderWorldModule>(units, "render_world", {"render"});
    Add<WPO::WorldPerformanceOverlayModule>(units, "world_performance_overlay", {"performance_overlay", "ui", "world_time", "world_ui", "world_asset", "text", "asset"});
    Add<POR::PerformanceOverlayRenderModule>(units, "performance_overlay_render", {"performance_overlay", "render", "render_world"});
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
    std::optional<PO::PerformanceOverlayOptions> options = PO::PerformanceOverlayOptions{true, "GyoTextTestLatin.ttf"};
    std::string contentRoot = GYO_PERFORMANCE_OVERLAY_CONTENT;
    WT::Nanoseconds frame = 25 * kMs;
    // The Worlds list the overlay's units (false: the Product carries them, no World lists them).
    bool listed = true;
};

O::ProductDescription Describe(const Setup& setup) {
    seen.clear();
    O::ProductDescription d;
    d.name = "overlay";
    if (setup.options) d.options.Set(*setup.options);
    if (!setup.contentRoot.empty()) {
        GYO::Engine::WorldAsset::AssetOptions assets;
        assets.contentRoot = setup.contentRoot;
        d.options.Set(assets);
    }
    O::WorldDescription game;
    game.name = "Game";
    game.units = {"entity_ids", "world_time", "world_asset", "transform", "camera", "input", "window", "world_ui"};
    if (setup.listed) game.units.push_back("world_performance_overlay");
    // The allotter's range starts above the camera the test puts.
    game.options.Set(GYO::Engine::EntityIds::EntityIdsOptions{1000, 0xFFFF'FFFFULL});
    game.prepare.push_back(TimeAndCamera(setup.frame));
    d.worlds.push_back(std::move(game));
    O::WorldDescription render;
    render.name = "Render";
    render.extractFrom = "Game";
    render.units = {"entity_ids", "world_time", "render_world"};
    if (setup.listed) render.units.push_back("performance_overlay_render");
    render.build = [](O::WorldSetup& s) { s.Registrar().AddSystem<&Record>(At("TestRecord", RW::kSubmitStage)); };
    d.worlds.push_back(std::move(render));
    return d;
}

std::unique_ptr<O::Product> Make(const Setup& setup = {}) {
    auto built = O::Product::Build(Describe(setup), Units());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    return std::move(*built);
}

std::string BuildFailure(const Setup& setup) {
    auto built = O::Product::Build(Describe(setup), Units());
    if (built) return {};
    std::string text;
    for (const O::UnitReportedError& e : built.error().unitErrors) text += e.unit + " " + e.code + " " + e.message + "\n";
    return text;
}

void Frames(O::Product& p, const int count = 1) {
    for (int i = 0; i < count; ++i) {
        auto ran = p.RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }
}

K::World& Game(O::Product& p) { return p.World("Game").GetWorld(); }

// The overlay's root: the one UiRoot at kOverlayOrder.
std::optional<K::EntityId> OverlayRoot(K::World& w) {
    for (const K::EntityId id : w.Entities()) {
        const Ui::UiRoot* root = w.Get<Ui::UiRoot>(id);
        if (root != nullptr && root->order == PO::kOverlayOrder) return id;
    }
    return std::nullopt;
}

const Ui::UiRoot& RootOf(K::World& w) {
    const auto id = OverlayRoot(w);
    REQUIRE(id.has_value());
    return *w.Get<Ui::UiRoot>(*id);
}

std::string Summary(K::World& w) {
    const auto id = OverlayRoot(w);
    REQUIRE(id.has_value());
    const Ui::UiBindingValue* value = w.Get<Ui::UiBindings>(*id)->Find("summary");
    REQUIRE(value != nullptr);
    return std::get<std::string>(*value);
}

std::vector<std::string> Lines(K::World& w) {
    const auto id = OverlayRoot(w);
    REQUIRE(id.has_value());
    const Ui::UiBindingValue* value = w.Get<Ui::UiBindings>(*id)->Find("lines");
    REQUIRE(value != nullptr);
    std::vector<std::string> lines;
    for (const Ui::UiListItem& item : std::get<Ui::UiList>(*value).items) lines.push_back(std::get<std::string>(item.fields.at("line")));
    return lines;
}

void SetVisible(K::World& w, const bool visible) { w.ResourceMut<PO::PerformanceOverlayConfig>()->visible = visible; }

void SetFrame(K::World& w, const WT::Nanoseconds frame) { w.SetResource(WT::TimeSampling{frame, WT::SamplingMode::ManualDelta}); }

// The overlay's graph pass: the last pass of the frame, when it draws in the overlay's viewport.
const R::Pass2D* GraphPass() {
    if (seen.empty()) return nullptr;
    const auto* pass = std::get_if<R::Pass2D>(&seen.back());
    if (pass == nullptr || !pass->viewport) return nullptr;
    return pass;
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
    CHECK(intervals.MeanMilliseconds() == doctest::Approx(20.0));
    CHECK(intervals.MaxMilliseconds() == doctest::Approx(30.0));
    CHECK(intervals.FramesPerSecond() == doctest::Approx(50.0));
    // 130 more, 1 ms to 130 ms: the last 120 (Bevy's history length) are kept, 11 ms to 130 ms.
    for (std::int64_t i = 1; i <= 130; ++i) intervals.Push(i * kMs);
    REQUIRE_MESSAGE(intervals.Size() == 120, "[po-history-size] at most 120 kept: " << intervals.Size());
    CHECK_MESSAGE(intervals.At(0) == 11 * kMs, "[po-history-oldest] the oldest dropped first");
    CHECK(intervals.At(119) == 130 * kMs);
    CHECK(intervals.MaxMilliseconds() == doctest::Approx(130.0));
}

TEST_CASE("performance_overlay: its root is over every other, takes no input and shows the frame rate of real time") {
    auto p = Make();
    Frames(*p, 10);
    const Ui::UiRoot& root = RootOf(Game(*p));
    // Bevy's FPS_OVERLAY_ZINDEX: over every order but the 32 left above it.
    CHECK_MESSAGE(root.order == std::numeric_limits<std::int32_t>::max() - 32, "[po-order-top] " << root.order);
    CHECK_MESSAGE(!root.acceptsInput, "[po-no-input]");
    CHECK_MESSAGE(root.canvas == "shown", "[po-shown]");
    CHECK_MESSAGE(Summary(Game(*p)) == "40.0 FPS  25.0 ms  max 25.0 ms", "[po-summary] " << Summary(Game(*p)));
    const auto id = OverlayRoot(Game(*p));
    const Ui::UiRootState* state = Game(*p).Get<Ui::UiRootState>(*id);
    REQUIRE(state != nullptr);
    CHECK_MESSAGE(!state->failure.has_value(), "the document lays out: " << (state->failure ? state->failure->message : std::string()));
    CHECK(state->camera == std::optional<K::EntityId>(kCamera));
}

TEST_CASE("performance_overlay: the numbers are written every 100 ms of real time, and at once when it is shown again") {
    auto p = Make();
    Frames(*p, 6);
    SetVisible(Game(*p), false);
    Frames(*p);
    SetVisible(Game(*p), true);
    SetFrame(Game(*p), 50 * kMs);
    Frames(*p);
    const std::string shownAgain = Summary(Game(*p));
    CHECK_MESSAGE(shownAgain != "40.0 FPS  25.0 ms  max 25.0 ms", "[po-write-on-show] written as it is shown: " << shownAgain);
    Frames(*p);
    CHECK_MESSAGE(Summary(Game(*p)) == shownAgain, "[po-refresh-wait] 50 ms after: not yet");
    Frames(*p);
    CHECK_MESSAGE(Summary(Game(*p)) != shownAgain, "[po-refresh] 100 ms after: written again");
}

TEST_CASE("performance_overlay: hidden, its root shows nothing and no graph is drawn, but it goes on measuring") {
    auto p = Make();
    Frames(*p, 4);
    REQUIRE(GraphPass() != nullptr);
    const std::size_t before = Game(*p).Resource<PO::PerformanceOverlayGraph>()->intervals.Size();
    SetVisible(Game(*p), false);
    Frames(*p, 5);
    CHECK_MESSAGE(RootOf(Game(*p)).canvas == "hidden", "[po-hide-canvas]");
    CHECK_MESSAGE(GraphPass() == nullptr, "[po-hide-graph] no graph pass while hidden");
    CHECK_MESSAGE(!Game(*p).Resource<PO::PerformanceOverlayGraph>()->shown, "[po-hide-graph]");
    SetVisible(Game(*p), true);
    Frames(*p);
    CHECK(RootOf(Game(*p)).canvas == "shown");
    REQUIRE(GraphPass() != nullptr);
    CHECK_MESSAGE(Game(*p).Resource<PO::PerformanceOverlayGraph>()->intervals.Size() == before + 6,
                  "[po-measure-hidden] the hidden frames were measured");
}

TEST_CASE("performance_overlay: PerformanceOverlayOptions::visible false starts it hidden") {
    Setup setup;
    setup.options->visible = false;
    auto p = Make(setup);
    Frames(*p, 3);
    CHECK_MESSAGE(!Game(*p).Resource<PO::PerformanceOverlayConfig>()->visible, "[po-options-visible]");
    CHECK(RootOf(Game(*p)).canvas == "hidden");
    CHECK(GraphPass() == nullptr);
}

TEST_CASE("performance_overlay: the author's lines go under the numbers, the first eight") {
    auto p = Make();
    PO::PerformanceOverlayLines given;
    for (int i = 0; i < 10; ++i) given.lines.push_back("line " + std::to_string(i));
    Game(*p).SetResource(given);
    Frames(*p, 5);
    const std::vector<std::string> lines = Lines(Game(*p));
    REQUIRE_MESSAGE(lines.size() == PO::kLines, "[po-lines] " << lines.size());
    CHECK(lines.front() == "line 0");
    CHECK(lines.back() == "line 7");
}

TEST_CASE("performance_overlay: a World replaced goes on with the same frame intervals") {
    auto p = Make();
    Frames(*p, 5);
    REQUIRE(Game(*p).Resource<PO::PerformanceOverlayGraph>()->intervals.Size() == 5);
    auto replaced = p->ReplaceWorld("Game", {});
    REQUIRE_MESSAGE(static_cast<bool>(replaced), (replaced ? std::string() : replaced.error().message));
    Frames(*p, 3);
    CHECK_MESSAGE(Game(*p).Resource<PO::PerformanceOverlayGraph>()->intervals.Size() == 8, "[po-history-kept]");
}

TEST_CASE("performance_overlay_render: one bar per interval in the overlay's viewport, higher and redder as it is slower") {
    Setup setup;
    setup.frame = 5 * kMs;
    auto p = Make(setup);
    Frames(*p, 3);
    // Halfway between the scale's fastest and slowest on a log2 scale (their geometric mean): half the band.
    const double middle = std::sqrt(POR::kGraphFastest * POR::kGraphSlowest);
    SetFrame(Game(*p), static_cast<WT::Nanoseconds>(std::llround(middle * 1e9)));
    Frames(*p);
    SetFrame(Game(*p), 40 * kMs);
    Frames(*p);
    const R::Pass2D* pass = GraphPass();
    REQUIRE(pass != nullptr);
    const PO::PerformanceOverlayGraph& graph = *Game(*p).Resource<PO::PerformanceOverlayGraph>();
    CHECK_MESSAGE(pass->viewport->width == 1600, "[po-graph-viewport] in the root's viewport");
    CHECK(pass->viewport->height == 900);
    CHECK_MESSAGE(pass->draws.size() == 1, "[po-graph-one-draw]");
    const std::vector<Bar> bars = Bars(*pass);
    REQUIRE_MESSAGE(bars.size() == graph.intervals.Size(), "[po-graph-bars] one bar per interval: " << bars.size());
    REQUIRE(bars.size() == 5);
    // 5 ms is faster than the scale's fastest (13.9 ms): the least height; 40 ms is slower than its slowest: the band.
    CHECK_MESSAGE(bars.front().height == doctest::Approx(POR::kLeastBarHeight), "[po-graph-height] " << bars.front().height);
    CHECK_MESSAGE(bars.back().height == doctest::Approx(graph.area.height), "[po-graph-height] " << bars.back().height);
    CHECK_MESSAGE(bars[3].height == doctest::Approx(graph.area.height / 2.0F).epsilon(0.01), "[po-graph-height] log2: " << bars[3].height);
    CHECK_MESSAGE(bars.front().colour.g > bars.front().colour.r, "[po-graph-colour] a fast frame is green");
    CHECK_MESSAGE(bars.back().colour.r == 255, "[po-graph-colour] a slow frame is red");
    CHECK(bars.back().colour.g == 0);
}

TEST_CASE("performance_overlay: no font, or one it cannot read, is a startup error of a World that lists it, that says which") {
    Setup none;
    none.options->font.clear();
    CHECK_MESSAGE(BuildFailure(none).find("PO-E1") != std::string::npos, "[po-e1] " << BuildFailure(none));
    Setup noOptions;
    noOptions.options.reset();
    CHECK(BuildFailure(noOptions).find("PO-E1") != std::string::npos);
    Setup absolute;
    absolute.options->font = "/GyoTextTestLatin.ttf";
    CHECK(BuildFailure(absolute).find("PO-E1") != std::string::npos);
    Setup noRoot;
    noRoot.contentRoot.clear();
    CHECK(BuildFailure(noRoot).find("PO-E1") != std::string::npos);
    Setup missing;
    missing.options->font = "no_such_font.ttf";
    CHECK_MESSAGE(BuildFailure(missing).find("PO-E2") != std::string::npos, "[po-e2] " << BuildFailure(missing));
    Setup notFont;
    notFont.options->font = "not_a_font.md";
    CHECK_MESSAGE(BuildFailure(notFont).find("PO-E3") != std::string::npos, "[po-e3] " << BuildFailure(notFont));
    // Carried by the executable, listed by no World: no font is no error.
    Setup unlisted;
    unlisted.listed = false;
    unlisted.options.reset();
    CHECK_MESSAGE(BuildFailure(unlisted).empty(), "[po-unlisted] " << BuildFailure(unlisted));
}
