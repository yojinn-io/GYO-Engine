#include "engine/world_performance_overlay/WorldPerformanceOverlayModule.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "OverlayDocument.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/asset/ReadWholeFile.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/text/FontData.hpp"
#include "engine/text/FontLoader.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/ui/UiText.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_time/TimeTypes.hpp"

namespace GYO::Engine::WorldPerformanceOverlay {

namespace {

using namespace PerformanceOverlay;

using Kernel::SystemResult;
using Orchestration::DefaultSchedules;

// The Product's part: the font, the document and the frame intervals, which a World replaced goes on with. A font that
// could not be read is the startup error of each World the unit joins (Finish), not of the Product: an executable carries
// every unit it links, listed by a World or not.
struct OverlayState final {
    struct FontProblem final {
        std::string code;
        std::string message;
    };
    std::optional<Text::FontData> font;
    std::optional<FontProblem> problem;
    std::shared_ptr<const Ui::UiDocument> document;
    bool visible = true;
    FrameIntervals intervals;
};

// This World's part: its root (none until spawned) and the real time since the numbers were last written.
struct OverlayDraw final {
    static constexpr bool kInSummary = false;
    OverlayState* state = nullptr;
    std::optional<Kernel::EntityId> root;
    std::int64_t sinceWritten = 0;
    // The numbers were written since the root was last shown.
    bool written = false;
};

struct SpawnOverlaySystem final {
    static constexpr std::string_view kName = "SpawnPerformanceOverlay";
};
struct UpdateOverlaySystem final {
    static constexpr std::string_view kName = "UpdatePerformanceOverlay";
};

// One decimal place.
std::string Tenths(const double value) {
    const long tenths = std::lround(value * 10.0);
    return std::to_string(tenths / 10) + "." + std::to_string(std::labs(tenths % 10));
}

std::string Summary(const FrameIntervals& intervals) {
    if (intervals.Size() == 0) return "-- FPS";
    return Tenths(intervals.FramesPerSecond()) + " FPS  " + Tenths(intervals.MeanMilliseconds()) + " ms  max " +
           Tenths(intervals.MaxMilliseconds()) + " ms";
}

Ui::UiList Lines(const PerformanceOverlayLines& given) {
    Ui::UiList list;
    const std::size_t count = std::min(given.lines.size(), kLines);
    for (std::size_t i = 0; i < count; ++i) {
        Ui::UiListItem item;
        item.fields.emplace(std::string(Detail::kLineField), given.lines[i]);
        list.items.push_back(std::move(item));
    }
    return list;
}

std::string CanvasOf(const bool visible) { return std::string(visible ? Detail::kShownCanvas : Detail::kHiddenCanvas); }

Ui::UiBindings Bindings(const FrameIntervals& intervals, const PerformanceOverlayLines& lines) {
    Ui::UiBindings bindings;
    bindings.Set(std::string(Detail::kSummaryBinding), Summary(intervals));
    bindings.Set(std::string(Detail::kLinesBinding), Lines(lines));
    return bindings;
}

// The font into the World's UiText, then the root (once; it appears after this stage's sync point).
SystemResult SpawnOverlay(Kernel::Res<PerformanceOverlayConfig> config, Kernel::Res<PerformanceOverlayLines> lines,
                          Kernel::ResMut<OverlayDraw> draw, Kernel::ResMut<Ui::UiText> text,
                          Kernel::Spawn<Kernel::Bundle<Ui::UiRoot, Ui::UiRootState, Ui::UiBindings>> spawn) {
    OverlayState& state = *draw.Read().state;
    if (!text.Read().HasFont(Detail::kFontId)) {
        // The font's bytes were checked when it was read (FontData::FromBytes): only memory can fail here.
        if (auto added = text->AddFont(std::string(Detail::kFontId), *state.font); !added) {
            GYO_ASSERT(false && "performance_overlay: a checked font could not be added");
        }
    }
    if (draw.Read().root) return {};
    Ui::UiRoot root;
    root.document = state.document;
    root.canvas = CanvasOf(config->visible);
    root.order = kOverlayOrder;
    root.acceptsInput = false;
    auto id = spawn.New(std::move(root), Ui::UiRootState{}, Bindings(state.intervals, *lines));
    if (!id) return Base::Err(std::move(id.error()));
    draw->root = *id;
    draw->written = config->visible;
    return {};
}

// The frame's interval into the history; the root's canvas as the config says; while shown, the numbers every
// kRefreshNanoseconds (and at once when it is shown again).
SystemResult UpdateOverlay(Kernel::Res<WorldTime::RealTime> time, Kernel::Res<PerformanceOverlayConfig> config,
                           Kernel::Res<PerformanceOverlayLines> lines, Kernel::ResMut<OverlayDraw> draw,
                           Kernel::Query<Kernel::Write<Ui::UiRoot>, Kernel::Write<Ui::UiBindings>> roots) {
    OverlayState& state = *draw.Read().state;
    state.intervals.Push(time->delta);
    if (!draw.Read().root) return {};
    const Kernel::EntityId id = *draw.Read().root;
    const std::string canvas = CanvasOf(config->visible);
    if (auto root = roots.GetMut<Ui::UiRoot>(id); root && root.Read().canvas != canvas) root->canvas = canvas;
    if (!config->visible) {
        if (draw.Read().written) draw->written = false;
        return {};
    }
    const std::int64_t since = draw.Read().sinceWritten + time->delta;
    if (draw.Read().written && since < kRefreshNanoseconds) {
        draw->sinceWritten = since;
        return {};
    }
    if (auto bindings = roots.GetMut<Ui::UiBindings>(id)) *bindings = Bindings(state.intervals, *lines);
    draw->sinceWritten = 0;
    draw->written = true;
    return {};
}

// What performance_overlay_render draws: shown while the config shows it and the root is laid out on a camera.
SystemResult PublishOverlayGraph(Kernel::Res<PerformanceOverlayConfig> config, Kernel::Res<OverlayDraw> draw,
                                 Kernel::Query<Kernel::Read<Ui::UiRootState>> roots, Kernel::ResMut<PerformanceOverlayGraph> graph) {
    const Ui::UiRootState* state = draw->root ? roots.Get<Ui::UiRootState>(*draw->root) : nullptr;
    const bool shown = config->visible && state != nullptr && state->camera.has_value() && !state->failure.has_value();
    if (!shown) {
        if (graph.Read().shown) graph->shown = false;
        return {};
    }
    PerformanceOverlayGraph& out = *graph;
    out.shown = true;
    out.viewportPosition = state->viewportPosition;
    out.viewport = state->viewport;
    out.designSize = Detail::DesignSize();
    out.area = Detail::GraphArea();
    out.intervals = draw->state->intervals;
    return {};
}

// Why the font is not there; its code is what Configure reports.
enum class FontFailureCode : std::uint8_t {
    // PO-E1: no font given, not a relative content path, or the product gives no content root.
    BadPath = 1,
    // PO-E2: the file cannot be read.
    Unreadable,
    // PO-E3: not a font the text Module takes.
    NotFont,
};
[[nodiscard]] constexpr const char* ToString(const FontFailureCode code) noexcept {
    switch (code) {
    case FontFailureCode::BadPath: return "PO-E1";
    case FontFailureCode::Unreadable: return "PO-E2";
    case FontFailureCode::NotFont: return "PO-E3";
    }
    return "Unknown";
}
using FontFailure = Base::Error<FontFailureCode>;

Base::Result<Text::FontData, FontFailure> ReadFont(const Orchestration::ProductSetup& setup, const PerformanceOverlayOptions& options) {
    const std::string what = "PerformanceOverlayOptions::font '" + options.font + "'";
    if (options.font.empty()) {
        return Base::Err(FontFailure::Make(FontFailureCode::BadPath, "PerformanceOverlayOptions::font is not given (the engine has no font)"));
    }
    const auto* assets = setup.Options<WorldAsset::AssetOptions>();
    if (assets == nullptr || assets->contentRoot.empty()) {
        return Base::Err(FontFailure::Make(FontFailureCode::BadPath,
                                           what + ": the product gives no content root (world_asset's AssetOptions::contentRoot)"));
    }
    if (!Asset::IsRelativeContentPath(options.font)) {
        return Base::Err(FontFailure::Make(FontFailureCode::BadPath, what + " is not a relative content path"));
    }
    const std::string path = Asset::JoinContentRoot(assets->contentRoot, options.font);
    auto bytes = Asset::ReadWholeFile(path, Text::FontLoader::kDefaultMaxBytes);
    if (!bytes) {
        return Base::Err(FontFailure::Make(FontFailureCode::Unreadable, what + " cannot be read (" + path + "): " + Base::Describe(bytes.error())));
    }
    auto font = Text::FontData::FromBytes(std::move(*bytes));
    if (!font) {
        return Base::Err(FontFailure::Make(FontFailureCode::NotFont, what + " is not a font it can draw: " + Base::Describe(font.error())));
    }
    return std::move(*font);
}

Kernel::SystemOptions At(std::string name, std::string_view stage) {
    Kernel::SystemOptions options;
    options.name = std::move(name);
    Kernel::Mount mount;
    mount.schedule = std::string(DefaultSchedules::frame);
    mount.stage = std::string(stage);
    options.mounts.push_back(std::move(mount));
    return options;
}

} // namespace

void WorldPerformanceOverlayModule::Configure(Orchestration::ProductSetup& setup) {
    const PerformanceOverlayOptions* given = setup.Options<PerformanceOverlayOptions>();
    const PerformanceOverlayOptions options = given != nullptr ? *given : PerformanceOverlayOptions{};
    auto document = Detail::MakeOverlayDocument();
    GYO_ASSERT(document.has_value() && "world_performance_overlay's own document is a valid gyo.ui document");
    OverlayState state{std::nullopt, std::nullopt, std::move(*document), options.visible, {}};
    if (auto font = ReadFont(setup, options)) {
        state.font = std::move(*font);
    } else {
        state.problem = OverlayState::FontProblem{ToString(font.error().code), font.error().message};
    }
    setup.Buffer().Create<OverlayState>(std::move(state));
}

void WorldPerformanceOverlayModule::Build(Orchestration::WorldSetup& setup) {
    auto* state = setup.ProductBuffer().Find<OverlayState>();
    GYO_ASSERT(state != nullptr && "world_performance_overlay's Configure makes its state before any World is built");
    if (state->problem) return;  // reported by Finish
    Kernel::Registrar& r = setup.Registrar();
    r.Resource<PerformanceOverlayConfig>({.name = "PerformanceOverlayConfig"});
    r.Resource<PerformanceOverlayLines>({.name = "PerformanceOverlayLines"});
    r.Resource<PerformanceOverlayGraph>({.name = "PerformanceOverlayGraph"});
    r.Resource<OverlayDraw>({.name = "PerformanceOverlayDraw"});
    r.AddSystem<&SpawnOverlay>(At(std::string(SpawnOverlaySystem::kName), DefaultSchedules::update));
    Kernel::SystemOptions update = At(std::string(UpdateOverlaySystem::kName), DefaultSchedules::update);
    update.mounts.front().after.push_back(SpawnOverlaySystem{});
    r.AddSystem<&UpdateOverlay>(std::move(update));
    r.AddSystem<&PublishOverlayGraph>(At("PublishPerformanceOverlayGraph", DefaultSchedules::last));
    setup.Prepare([state](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        world.SetResource(PerformanceOverlayConfig{state->visible});
        world.SetResource(PerformanceOverlayLines{});
        world.SetResource(PerformanceOverlayGraph{});
        world.SetResource(OverlayDraw{state, std::nullopt, 0, false});
        return {};
    });
}

void WorldPerformanceOverlayModule::Finish(const Kernel::FrozenRegistry& /*registry*/, Orchestration::WorldFinish& context) {
    const auto* state = context.ProductBuffer().Find<OverlayState>();
    if (state != nullptr && state->problem) context.Report(state->problem->code, state->problem->message);
}

} // namespace GYO::Engine::WorldPerformanceOverlay
