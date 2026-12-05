#include "engine/world_performance_overlay/WorldPerformanceOverlayModule.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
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
#include "engine/os/Process.hpp"
#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/text/FontData.hpp"
#include "engine/ui/UiAsset.hpp"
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

// The Product's part, read only after Configure: the options and the engine's document.
struct OverlaySettings final {
    PerformanceOverlayOptions options;
    std::shared_ptr<const Ui::UiDocument> engineDocument;
};

// This World's part: the assets asked for (none until first shown), the document shown and the bindings it declares,
// and the real time since the numbers were last written.
struct OverlayStatus final {
    static constexpr bool kInSummary = false;
    PerformanceOverlayOptions options;
    std::shared_ptr<const Ui::UiDocument> engineDocument;
    std::optional<Asset::Handle<Text::FontData>> font{};
    std::optional<Asset::Handle<Ui::UiAsset>> document{};
    std::shared_ptr<const Ui::UiDocument> shown;
    std::unordered_set<std::string> declared;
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
constexpr double kNanosecondsPerSecond = 1'000'000'000.0;
constexpr double kBytesPerMebibyte = 1024.0 * 1024.0;

// One decimal place, and a unit.
std::string Tenths(const double value, const char* unit = "") {
    char text[48];
    std::snprintf(text, sizeof text, "%.1f%s", value, unit);
    return text;
}

std::string Memory() {
    const auto bytes = OS::Process::ResidentMemoryBytes();
    return bytes ? Tenths(static_cast<double>(*bytes) / kBytesPerMebibyte, " MiB") : std::string("n/a");
}

const char* Level(const double nanoseconds, const PerformanceOverlayConfig& config) {
    return FrameLevelName(FrameLevelOf(nanoseconds / kNanosecondsPerSecond, 1.0 / config.targetFps, 1.0 / config.minFps));
}

// The values of the bindings the document declares, and of no other.
Ui::UiBindings Bindings(const std::unordered_set<std::string>& declared, const FrameIntervals& intervals,
                        const PerformanceOverlayConfig& config, const PerformanceOverlayLines& lines) {
    Ui::UiBindings bindings;
    const auto set = [&](const std::string& id, auto make) {
        if (declared.contains(id)) bindings.Set(id, make());
    };
    const bool measured = intervals.Size() > 0;
    const double mean = intervals.MeanNanoseconds();
    const auto max = static_cast<double>(intervals.MaxNanoseconds());
    const std::string level = kLevelSuffix;
    set(kFpsBinding, [&] { return measured ? Tenths(intervals.FramesPerSecond()) : std::string("--"); });
    set(kFpsBinding + level, [&] { return std::string(Level(mean, config)); });
    set(kFrameBinding, [&] { return measured ? Tenths(mean / kNanosecondsPerMillisecond, " ms") : std::string("--"); });
    set(kFrameBinding + level, [&] { return std::string(Level(mean, config)); });
    set(kMaxBinding, [&] { return measured ? Tenths(max / kNanosecondsPerMillisecond, " ms") : std::string("--"); });
    set(kMaxBinding + level, [&] { return std::string(Level(max, config)); });
    set(kMemoryBinding, [] { return Memory(); });
    set(kLinesBinding, [&] {
        Ui::UiList list;
        for (const PerformanceOverlayLine& line : lines.lines) {
            Ui::UiListItem item;
            item.fields.emplace(kLabelField, line.label);
            item.fields.emplace(kValueField, line.value);
            list.items.push_back(std::move(item));
        }
        return list;
    });
    return bindings;
}

// The frame's interval into the history, shown or not.
SystemResult MeasureFrame(Kernel::Res<WorldTime::RealTime> time, Kernel::ResMut<PerformanceOverlayHistory> history) {
    history->intervals.Push(time->delta);
    return {};
}

void Tell(Kernel::ResMut<PerformanceOverlayFailure>& failure, const Asset::AssetLoadFailure* told) {
    if (told != nullptr && !failure.Read().asset) failure->asset = *told;
}

// Shown: the document and its font asked for, then, once they are loaded, the root (it appears after this stage's
// sync point) with the numbers as they are. Hidden: no root. A font or a document that was refused or did not load:
// PerformanceOverlayFailure, and no root. A font text cannot add: the root's failure (FontUnusable, as world_ui's).
SystemResult ShowOverlay(Kernel::Res<PerformanceOverlayConfig> config, Kernel::Res<PerformanceOverlayHistory> history,
                         Kernel::Res<PerformanceOverlayLines> lines, Kernel::Res<WorldAsset::AssetView> assets,
                         Kernel::Res<WorldAsset::AssetRequests> requests, Kernel::ResMut<OverlayStatus> status,
                         Kernel::ResMut<PerformanceOverlayFailure> failure, Kernel::ResMut<Ui::UiText> text, OverlayRoots roots,
                         OverlaySpawn spawn, Kernel::Despawn despawn) {
    const std::vector<Kernel::EntityId> shown = roots.Entities();
    if (!config->visible) {
        for (const Kernel::EntityId id : shown) despawn.Entity(id);
        return {};
    }
    if (!shown.empty()) return {};
    const OverlayStatus& now = status.Read();
    Ui::UiRoot root;
    Ui::UiRootState state;
    if (!now.options.document.empty()) {
        // The author's document: world_ui loads its fonts.
        if (!now.document) status->document = requests->Load<Ui::UiAsset>(Asset::AssetId(now.options.document));
        const Ui::UiAsset* document = assets->Get(*status.Read().document);
        if (document == nullptr) {
            Tell(failure, assets->Failure(*status.Read().document));
            return {};
        }
        root.document = *status.Read().document;
        status->shown = document->document;
    } else {
        if (!now.font) status->font = requests->Load<Text::FontData>(Asset::AssetId(now.options.font));
        const Text::FontData* font = assets->Get(*status.Read().font);
        if (font == nullptr) {
            Tell(failure, assets->Failure(*status.Read().font));
            return {};
        }
        if (!text.Read().HasFont(Detail::kFontId)) {
            if (auto added = text->AddFont(std::string(Detail::kFontId), *font); !added) {
                state.failure = Ui::UiFailure(Ui::UiFailureCode::FontUnusable, "font '" + now.options.font + "' could not be added", {},
                                              {}, Base::CauseDetail(added.error()));
            }
        }
        root.document = now.engineDocument;
        status->shown = now.engineDocument;
    }
    status->declared = Detail::DeclaredBindings(*status.Read().shown);
    root.canvas = kCanvas;
    root.order = kOverlayOrder;
    root.acceptsInput = false;
    auto id = spawn.New(std::move(root), std::move(state), Bindings(status.Read().declared, history->intervals, *config, *lines),
                        PerformanceOverlayRoot{});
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
    roots.ForEach([&](Kernel::EntityId, Kernel::Mut<Ui::UiBindings> bindings) {
        *bindings = Bindings(status.Read().declared, history->intervals, *config, *lines);
    });
    status->sinceWritten = 0;
    return {};
}

// What performance_overlay_render draws: shown while the root is laid out on a camera and its document has a "graph"
// element and the graph's colours. The element's place is its layout's, in pixels of the camera's viewport.
SystemResult PublishOverlayGraph(Kernel::Res<PerformanceOverlayConfig> config, Kernel::Res<PerformanceOverlayHistory> history,
                                 Kernel::Res<OverlayStatus> status,
                                 Kernel::Query<Kernel::With<PerformanceOverlayRoot>, Kernel::Read<Ui::UiRootState>, Kernel::Read<Ui::UiBindings>> roots,
                                 Kernel::ResMut<PerformanceOverlayFailure> failure, Kernel::ResMut<PerformanceOverlayGraph> graph) {
    const auto hide = [&]() -> SystemResult {
        if (graph.Read().shown) graph->shown = false;
        return {};
    };
    Kernel::EntityId root = 0;
    const Ui::UiRootState* state = nullptr;
    for (const Kernel::EntityId id : roots.Entities()) {
        root = id;
        state = roots.Get<Ui::UiRootState>(id);
    }
    if (!config->visible || state == nullptr || !state->runtime || !state->camera.has_value() || state->failure.has_value() ||
        !(state->viewport.width > 0.0F) || !(state->viewport.height > 0.0F) || !status->shown ||
        !Detail::HasElement(*status->shown, kGraphElement)) {
        return hide();
    }
    std::vector<std::string> missing;
    const GraphColours colours = Detail::GraphColoursOf(*status->shown, missing);
    if (failure.Read().missingColours != missing) failure->missingColours = missing;
    if (!missing.empty()) return hide();
    const Ui::UiBindings* bindings = roots.Get<Ui::UiBindings>(root);
    auto layout = state->runtime->EvaluateLayout(bindings != nullptr ? bindings->Table() : Ui::UiBindingTable{}, state->viewport);
    if (!layout) return hide();
    const Ui::UiEvaluatedElement* area = nullptr;
    for (const Ui::UiEvaluatedElement& element : layout->elements) {
        if (element.id == kGraphElement && !element.listItemIndex) area = &element;
    }
    if (area == nullptr) return hide();
    PerformanceOverlayGraph& out = *graph;
    out.shown = true;
    out.camera = *state->camera;
    out.area = area->boundsPixels;
    out.fastestSeconds = 1.0 / (config->targetFps * 1.2);
    out.targetSeconds = 1.0 / config->targetFps;
    out.slowestSeconds = 1.0 / config->minFps;
    out.colours = colours;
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
                                                           .engineDocument = std::move(*document)});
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
    r.Resource<PerformanceOverlayFailure>({.name = "PerformanceOverlayFailure"});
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
        world.SetResource(PerformanceOverlayFailure{});
        world.SetResource(OverlayStatus{.options = settings->options, .engineDocument = settings->engineDocument});
        return {};
    });
}

} // namespace GYO::Engine::WorldPerformanceOverlay
