#include "engine/world_performance_overlay/WorldPerformanceOverlayModule.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "OverlayDocument.hpp"
#include "engine/asset/AssetId.hpp"
#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/asset/Handle.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/text/FontData.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/ui/UiRuntime.hpp"
#include "engine/ui/UiText.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_time/TimeTypes.hpp"

namespace GYO::Engine::WorldPerformanceOverlay {

namespace {

using namespace PerformanceOverlay;

using Kernel::SystemResult;
using Orchestration::DefaultSchedules;

// The Product's part, read only after Configure: the options and the document every World shows.
struct OverlaySettings final {
    PerformanceOverlayOptions options;
    std::shared_ptr<const Ui::UiDocument> document;
};

// This World's part: the document, the font asked for (none until first shown) and the real time since the numbers
// were last written.
struct OverlayStatus final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const Ui::UiDocument> document;
    std::string fontId;
    std::optional<Asset::Handle<Text::FontData>> font{};
    std::int64_t sinceWritten = 0;
};

struct MeasureFrameSystem final {
    static constexpr std::string_view kName = "MeasurePerformanceOverlayFrame";
};
struct WriteNumbersSystem final {
    static constexpr std::string_view kName = "WritePerformanceOverlayNumbers";
};

using OverlayRoots = Kernel::Query<Kernel::With<PerformanceOverlayRoot>, Kernel::Write<Ui::UiBindings>>;
using OverlaySpawn = Kernel::Spawn<Kernel::Bundle<Ui::UiRoot, Ui::UiRootState, Ui::UiBindings, PerformanceOverlayRoot>>;

constexpr double kNanosecondsPerMillisecond = 1'000'000.0;

// One decimal place.
std::string Tenths(const double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.1f", value);
    return text;
}

std::string Summary(const FrameIntervals& intervals) {
    if (intervals.Size() == 0) return "-- FPS";
    return Tenths(intervals.FramesPerSecond()) + " FPS  " + Tenths(intervals.MeanNanoseconds() / kNanosecondsPerMillisecond) +
           " ms  max " + Tenths(static_cast<double>(intervals.MaxNanoseconds()) / kNanosecondsPerMillisecond) + " ms";
}

Ui::UiList Lines(const PerformanceOverlayLines& given) {
    Ui::UiList list;
    const std::size_t count = std::min(given.lines.size(), kMaxLines);
    for (std::size_t i = 0; i < count; ++i) {
        Ui::UiListItem item;
        item.fields.emplace(std::string(Detail::kLineField), given.lines[i]);
        list.items.push_back(std::move(item));
    }
    return list;
}

Ui::UiBindings Bindings(const FrameIntervals& intervals, const PerformanceOverlayLines& lines) {
    Ui::UiBindings bindings;
    bindings.Set(std::string(Detail::kSummaryBinding), Summary(intervals));
    bindings.Set(std::string(Detail::kLinesBinding), Lines(lines));
    return bindings;
}

// The frame's interval into the history, shown or not.
SystemResult MeasureFrame(Kernel::Res<WorldTime::RealTime> time, Kernel::ResMut<PerformanceOverlayHistory> history) {
    history->intervals.Push(time->delta);
    return {};
}

// Shown: the font asked for, then, once it is loaded, the root (it appears after this stage's sync point) with the
// numbers as they are. Hidden: no root. A font that was refused or did not load: PerformanceOverlayFontFailure, and
// no root. A font text cannot add: the root's failure (FontUnusable, as world_ui's).
SystemResult ShowOverlay(Kernel::Res<PerformanceOverlayConfig> config, Kernel::Res<PerformanceOverlayHistory> history,
                         Kernel::Res<PerformanceOverlayLines> lines, Kernel::Res<WorldAsset::AssetView> assets,
                         Kernel::Res<WorldAsset::AssetRequests> requests, Kernel::ResMut<OverlayStatus> status,
                         Kernel::ResMut<PerformanceOverlayFontFailure> fontFailure, Kernel::ResMut<Ui::UiText> text, OverlayRoots roots,
                         OverlaySpawn spawn, Kernel::Despawn despawn) {
    const std::vector<Kernel::EntityId> shown = roots.Entities();
    if (!config->visible) {
        for (const Kernel::EntityId id : shown) despawn.Entity(id);
        return {};
    }
    if (!shown.empty()) return {};
    if (!status.Read().font) status->font = requests->Load<Text::FontData>(Asset::AssetId(status.Read().fontId));
    const Text::FontData* font = assets->Get(*status.Read().font);
    if (font == nullptr) {
        const Asset::AssetLoadFailure* failure = assets->Failure(*status.Read().font);
        if (failure != nullptr && !fontFailure.Read().failure) fontFailure->failure = *failure;
        return {};
    }
    if (fontFailure.Read().failure) fontFailure->failure.reset();
    Ui::UiRootState state;
    if (!text.Read().HasFont(Detail::kFontId)) {
        if (auto added = text->AddFont(std::string(Detail::kFontId), *font); !added) {
            state.failure = Ui::UiFailure(Ui::UiFailureCode::FontUnusable, "font '" + status.Read().fontId + "' could not be added",
                                          {}, {}, Base::CauseDetail(added.error()));
        }
    }
    Ui::UiRoot root;
    root.document = status.Read().document;
    root.canvas = std::string(Detail::kCanvas);
    root.order = kOverlayOrder;
    root.acceptsInput = false;
    auto id = spawn.New(std::move(root), std::move(state), Bindings(history->intervals, *lines), PerformanceOverlayRoot{});
    if (!id) return Base::Err(std::move(id.error()));
    status->sinceWritten = 0;
    return {};
}

// While shown, the numbers every PerformanceOverlayConfig::refreshNanoseconds of real time.
SystemResult WriteOverlayNumbers(Kernel::Res<WorldTime::RealTime> time, Kernel::Res<PerformanceOverlayConfig> config,
                                 Kernel::Res<PerformanceOverlayHistory> history, Kernel::Res<PerformanceOverlayLines> lines,
                                 Kernel::ResMut<OverlayStatus> status, OverlayRoots roots) {
    if (!config->visible) return {};
    const std::int64_t since = status.Read().sinceWritten + time->delta;
    if (since < config->refreshNanoseconds) {
        status->sinceWritten = since;
        return {};
    }
    roots.ForEach([&](Kernel::EntityId, Kernel::Mut<Ui::UiBindings> bindings) { *bindings = Bindings(history->intervals, *lines); });
    status->sinceWritten = 0;
    return {};
}

// What performance_overlay_render draws: shown while the root is laid out on a camera.
SystemResult PublishOverlayGraph(Kernel::Res<PerformanceOverlayConfig> config, Kernel::Res<PerformanceOverlayHistory> history,
                                 Kernel::Query<Kernel::With<PerformanceOverlayRoot>, Kernel::Read<Ui::UiRootState>> roots,
                                 Kernel::ResMut<PerformanceOverlayGraph> graph) {
    const Ui::UiRootState* state = nullptr;
    for (const Kernel::EntityId id : roots.Entities()) state = roots.Get<Ui::UiRootState>(id);
    const bool shown = config->visible && state != nullptr && state->camera.has_value() && !state->failure.has_value() &&
                       state->viewport.width > 0.0F && state->viewport.height > 0.0F;
    if (!shown) {
        if (graph.Read().shown) graph->shown = false;
        return {};
    }
    const Ui::UiCanvasFit fit = Ui::FitDesignCanvas(Detail::DesignSize(), state->viewport);
    PerformanceOverlayGraph& out = *graph;
    out.shown = true;
    out.camera = *state->camera;
    out.view = Math::Rect{-fit.offset.x / fit.scale, -fit.offset.y / fit.scale, state->viewport.width / fit.scale,
                          state->viewport.height / fit.scale};
    out.area = Detail::GraphArea();
    out.fastestSeconds = 1.0 / (config->targetFps * 1.2);
    out.slowestSeconds = 1.0 / config->minFps;
    out.intervals = history->intervals;
    return {};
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

template <class T>
void PutIfAbsent(Kernel::World& world, T value) {
    if (world.Resource<T>() == nullptr) world.SetResource(std::move(value));
}

} // namespace

void WorldPerformanceOverlayModule::Configure(Orchestration::ProductSetup& setup) {
    const PerformanceOverlayOptions* given = setup.Options<PerformanceOverlayOptions>();
    auto document = Detail::MakeOverlayDocument();
    GYO_ASSERT(document.has_value() && "world_performance_overlay's own document is a valid gyo.ui document");
    setup.Buffer().Create<OverlaySettings>(OverlaySettings{.options = given != nullptr ? *given : PerformanceOverlayOptions{},
                                                           .document = std::move(*document)});
}

void WorldPerformanceOverlayModule::Build(Orchestration::WorldSetup& setup) {
    const auto* settings = std::as_const(setup.ProductBuffer()).Find<OverlaySettings>();
    GYO_ASSERT(settings != nullptr && "world_performance_overlay's Configure makes its settings before any World is built");
    Kernel::Registrar& r = setup.Registrar();
    r.Component<PerformanceOverlayRoot>({.name = "PerformanceOverlayRoot"});
    r.Resource<PerformanceOverlayConfig>({.name = "PerformanceOverlayConfig"});
    r.Resource<PerformanceOverlayLines>({.name = "PerformanceOverlayLines"});
    r.Resource<PerformanceOverlayHistory>({.name = "PerformanceOverlayHistory"});
    r.Resource<PerformanceOverlayGraph>({.name = "PerformanceOverlayGraph"});
    r.Resource<PerformanceOverlayFontFailure>({.name = "PerformanceOverlayFontFailure"});
    r.Resource<OverlayStatus>({.name = "PerformanceOverlayStatus"});
    setup.CarryOver<PerformanceOverlayConfig>("PerformanceOverlayConfig");
    setup.CarryOver<PerformanceOverlayHistory>("PerformanceOverlayHistory");
    r.AddSystem<&MeasureFrame>(At(std::string(MeasureFrameSystem::kName), DefaultSchedules::update));
    // The numbers before the root: a root shown this frame has them as they are, and the time since starts after it.
    Kernel::SystemOptions write = At(std::string(WriteNumbersSystem::kName), DefaultSchedules::update);
    write.mounts.front().after.push_back(MeasureFrameSystem{});
    r.AddSystem<&WriteOverlayNumbers>(std::move(write));
    Kernel::SystemOptions show = At("ShowPerformanceOverlay", DefaultSchedules::update);
    show.mounts.front().after.push_back(WriteNumbersSystem{});
    r.AddSystem<&ShowOverlay>(std::move(show));
    r.AddSystem<&PublishOverlayGraph>(At("PublishPerformanceOverlayGraph", DefaultSchedules::last));
    setup.Prepare([settings](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        PutIfAbsent(world, PerformanceOverlayConfig{.visible = settings->options.visible});
        PutIfAbsent(world, PerformanceOverlayHistory{});
        world.SetResource(PerformanceOverlayLines{});
        world.SetResource(PerformanceOverlayGraph{});
        world.SetResource(PerformanceOverlayFontFailure{});
        world.SetResource(OverlayStatus{.document = settings->document, .fontId = settings->options.font});
        return {};
    });
}

} // namespace GYO::Engine::WorldPerformanceOverlay
