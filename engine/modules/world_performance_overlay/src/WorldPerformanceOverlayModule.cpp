#include "engine/world_performance_overlay/WorldPerformanceOverlayModule.hpp"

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

// The Product's part, made in Configure and put in each World as it is: the options, the engine's document and the
// font id it names.
struct OverlaySettings final {
    static constexpr bool kInSummary = false;
    PerformanceOverlayOptions options;
    std::shared_ptr<const Ui::UiDocument> engineDocument;
    std::string engineFontId;
};

// This World's part: the font asset or the author's document asked for (none until first shown) and the real time
// since the numbers were last written.
struct OverlayStatus final {
    static constexpr bool kInSummary = false;
    std::optional<Asset::Handle<Text::FontData>> fontHandle{};
    std::optional<Asset::Handle<Ui::UiAsset>> documentHandle{};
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

const char* LevelName(const double nanoseconds, const PerformanceOverlayConfig& config) {
    return FrameLevelName(FrameLevelOf(nanoseconds / kNanosecondsPerSecond, 1.0 / config.targetFps, 1.0 / config.minFps));
}

// What the numbers are written from: the frame intervals, the config, the author's lines and the process's memory.
struct Measured final {
    const FrameIntervals& intervals;
    const PerformanceOverlayConfig& config;
    const PerformanceOverlayLines& lines;
    const Base::Result<std::uint64_t, OS::OSError>& memory;
};

// The bindings, all of them (a document reads those it declares); the lines' items with the fields the document
// declares for them, as world_ui takes an item only with every field its declaration has and no other.
Ui::UiBindings Bindings(const Ui::UiDocument& document, const Measured& measured) {
    Ui::UiBindings bindings;
    const FrameIntervals& intervals = measured.intervals;
    const bool any = intervals.Size() > 0;
    const double mean = intervals.MeanNanoseconds();
    const auto max = static_cast<double>(intervals.MaxNanoseconds());
    bindings.Set(kFpsBinding, any ? Tenths(intervals.FramesPerSecond()) : std::string("--"));
    bindings.Set(kFrameBinding, any ? Tenths(mean / kNanosecondsPerMillisecond, " ms") : std::string("--"));
    bindings.Set(kMaxBinding, any ? Tenths(max / kNanosecondsPerMillisecond, " ms") : std::string("--"));
    bindings.Set(kFrameLevelBinding, std::string(LevelName(mean, measured.config)));
    bindings.Set(kMaxLevelBinding, std::string(LevelName(max, measured.config)));
    bindings.Set(kMemoryBinding, measured.memory ? Tenths(static_cast<double>(*measured.memory) / kBytesPerMebibyte, " MiB")
                                                 : std::string("n/a"));
    const auto fields = Detail::LineFields(document);
    Ui::UiList list;
    for (const PerformanceOverlayLine& line : measured.lines.lines) {
        Ui::UiListItem item;
        if (fields.contains(kLabelField)) item.fields.emplace(kLabelField, line.label);
        if (fields.contains(kValueField)) item.fields.emplace(kValueField, line.value);
        list.items.push_back(std::move(item));
    }
    bindings.Set(kLinesBinding, std::move(list));
    return bindings;
}

// The document shown: the engine's, or the author's as world_asset has it now (none until it is loaded).
std::shared_ptr<const Ui::UiDocument> DocumentNow(const OverlaySettings& settings, const OverlayStatus& status,
                                                  const WorldAsset::AssetView& assets) {
    if (settings.options.document.empty()) return settings.engineDocument;
    if (!status.documentHandle) return nullptr;
    const Ui::UiAsset* asset = assets.Get(*status.documentHandle);
    return asset != nullptr ? asset->document : nullptr;
}

// The frame's interval into the history, shown or not.
SystemResult MeasureFrame(Kernel::Res<WorldTime::RealTime> time, Kernel::ResMut<PerformanceOverlayHistory> history) {
    history->intervals.Push(time->delta);
    return {};
}

// The process's memory as the OS tells it now, its error told (and a failure told before cleared once it reads).
Base::Result<std::uint64_t, OS::OSError> ReadMemory(Kernel::ResMut<PerformanceOverlayFailure>& failure) {
    auto memory = OS::Process::ResidentMemoryBytes();
    if (memory) {
        if (failure.Read().memory) failure->memory.reset();
    } else {
        failure->memory = memory.error();
    }
    return memory;
}

void TellAssetFailure(Kernel::ResMut<PerformanceOverlayFailure>& failure, const Asset::AssetLoadFailure* told) {
    if (told != nullptr && !failure.Read().asset) failure->asset = *told;
}

// Shown: the font (the engine's document) or the author's document asked for, then, once loaded, the root (it appears
// after this stage's sync point) with the numbers as they are. Hidden: no root. A font or a document that was refused
// or did not load: PerformanceOverlayFailure, and no root. A font text cannot add: the root's failure (FontUnusable, as
// world_ui's).
SystemResult ShowOverlay(Kernel::Res<OverlaySettings> settings, Kernel::Res<PerformanceOverlayConfig> config,
                         Kernel::Res<PerformanceOverlayHistory> history, Kernel::Res<PerformanceOverlayLines> lines,
                         Kernel::Res<WorldAsset::AssetView> assets, Kernel::Res<WorldAsset::AssetRequests> requests,
                         Kernel::ResMut<OverlayStatus> status, Kernel::ResMut<PerformanceOverlayFailure> failure,
                         Kernel::ResMut<Ui::UiText> text, OverlayRoots roots, OverlaySpawn spawn, Kernel::Despawn despawn) {
    const std::vector<Kernel::EntityId> present = roots.Entities();
    if (!config->visible) {
        for (const Kernel::EntityId id : present) despawn.Entity(id);
        return {};
    }
    if (!present.empty()) return {};
    const PerformanceOverlayOptions& options = settings->options;
    Ui::UiRoot root;
    Ui::UiRootState state;
    if (!options.document.empty()) {
        // The author's document: world_ui loads its fonts.
        if (!status.Read().documentHandle) status->documentHandle = requests->Load<Ui::UiAsset>(Asset::AssetId(options.document));
        const Asset::Handle<Ui::UiAsset>& handle = *status.Read().documentHandle;
        if (assets->Get(handle) == nullptr) {
            TellAssetFailure(failure, assets->Failure(handle));
            return {};
        }
        root.document = handle;
    } else {
        if (!status.Read().fontHandle) status->fontHandle = requests->Load<Text::FontData>(Asset::AssetId(options.font));
        const Text::FontData* font = assets->Get(*status.Read().fontHandle);
        if (font == nullptr) {
            TellAssetFailure(failure, assets->Failure(*status.Read().fontHandle));
            return {};
        }
        if (!text.Read().HasFont(settings->engineFontId)) {
            if (auto added = text->AddFont(settings->engineFontId, *font); !added) {
                state.failure = Ui::UiFailure(Ui::UiFailureCode::FontUnusable, "font '" + options.font + "' could not be added", {}, {},
                                              Base::CauseDetail(added.error()));
            }
        }
        root.document = settings->engineDocument;
    }
    // Loaded now: a failure told before (a file put right and loaded again) is no longer so.
    if (failure.Read().asset) failure->asset.reset();
    const auto memory = ReadMemory(failure);
    Ui::UiBindings bindings = Bindings(*DocumentNow(*settings, status.Read(), *assets), {history->intervals, *config, *lines, memory});
    root.canvas = kCanvas;
    root.order = kOverlayOrder;
    root.acceptsInput = false;
    auto id = spawn.New(std::move(root), std::move(state), std::move(bindings), PerformanceOverlayRoot{});
    if (!id) return Base::Err(std::move(id.error()));
    status->sinceWritten = 0;
    return {};
}

// While shown, the numbers every PerformanceOverlayConfig::refreshNanoseconds of real time.
SystemResult WriteOverlayNumbers(Kernel::Res<OverlaySettings> settings, Kernel::Res<WorldTime::RealTime> time,
                                 Kernel::Res<PerformanceOverlayConfig> config, Kernel::Res<PerformanceOverlayHistory> history,
                                 Kernel::Res<PerformanceOverlayLines> lines, Kernel::Res<WorldAsset::AssetView> assets,
                                 Kernel::ResMut<OverlayStatus> status, Kernel::ResMut<PerformanceOverlayFailure> failure,
                                 OverlayRoots roots) {
    if (!config->visible) return {};
    const std::int64_t since = status.Read().sinceWritten + time->delta;
    if (since < config->refreshNanoseconds) {
        status->sinceWritten = since;
        return {};
    }
    status->sinceWritten = 0;
    const std::shared_ptr<const Ui::UiDocument> document = DocumentNow(*settings, status.Read(), *assets);
    if (!document) return {};
    const auto memory = ReadMemory(failure);
    roots.ForEach([&](Kernel::EntityId, Kernel::Mut<Ui::UiBindings> bindings) {
        *bindings = Bindings(*document, {history->intervals, *config, *lines, memory});
    });
    return {};
}

// What performance_overlay_render draws: shown while the root's document (the one world_ui laid out) has a "graph"
// element and the graph's colours, and the root is laid out on a camera. The element's place is its layout's, in
// pixels of the camera's viewport. The colours the document lacks are told while its root is laid out.
SystemResult PublishOverlayGraph(Kernel::Res<PerformanceOverlayConfig> config, Kernel::Res<PerformanceOverlayHistory> history,
                                 Kernel::Query<Kernel::With<PerformanceOverlayRoot>, Kernel::Read<Ui::UiRootState>, Kernel::Read<Ui::UiBindings>> roots,
                                 Kernel::ResMut<PerformanceOverlayFailure> failure, Kernel::ResMut<PerformanceOverlayGraph> graph,
                                 Kernel::ResMut<Ui::UiText> text) {
    const auto tellMissing = [&](std::vector<std::string> missing) {
        if (failure.Read().missingColours != missing) failure->missingColours = std::move(missing);
    };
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
    if (!config->visible || state == nullptr || !state->runtime) {
        tellMissing({});
        return hide();
    }
    const Ui::UiDocument& document = *state->runtime->Document();
    if (!Detail::HasElement(document, kGraphElement)) {
        tellMissing({});
        return hide();
    }
    Detail::GraphColoursRead colours = Detail::GraphColoursOf(document);
    const bool whole = colours.missing.empty();
    tellMissing(std::move(colours.missing));
    if (!whole) return hide();
    if (!state->camera.has_value() || state->failure.has_value() || !(state->viewport.width > 0.0F) || !(state->viewport.height > 0.0F)) {
        return hide();
    }
    const Ui::UiBindings* bindings = roots.Get<Ui::UiBindings>(root);
    auto layout = state->runtime->EvaluateLayout(bindings != nullptr ? bindings->Table() : Ui::UiBindingTable{}, state->viewport,
                                                 text.Get());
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
    out.fastestSeconds = 1.0 / (config->targetFps * kFastestOverTarget);
    out.targetSeconds = 1.0 / config->targetFps;
    out.slowestSeconds = 1.0 / config->minFps;
    out.colours = colours.colours;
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
    const auto font = (*document)->fonts.find((*document)->defaultFont);
    GYO_ASSERT(font != (*document)->fonts.end() && "world_performance_overlay's own document names its font");
    std::string fontId = font->second;
    setup.Buffer().Create<OverlaySettings>(OverlaySettings{.options = given != nullptr ? *given : PerformanceOverlayOptions{},
                                                           .engineDocument = std::move(*document),
                                                           .engineFontId = std::move(fontId)});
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
    r.Resource<OverlaySettings>({.name = "PerformanceOverlaySettings"});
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
        world.SetResource(OverlayStatus{});
        world.SetResource(*settings);
        return {};
    });
}

} // namespace GYO::Engine::WorldPerformanceOverlay
