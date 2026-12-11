#include "engine/world_picking/WorldPickingModule.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/base/Result.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/input/Input.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/Relationship.hpp"
#include "engine/kernel/World.hpp"
#include "engine/picking/Events.hpp"
#include "engine/picking/Hits.hpp"
#include "engine/picking/PickingState.hpp"
#include "engine/picking/StepPicking.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

#include "SettingsText.hpp"

namespace GYO::Engine::WorldPicking {

std::optional<Picking::PointerLocation> PointerLocations::Of(const Picking::PointerId pointer) const {
    const auto found = std::ranges::lower_bound(entries_, pointer, {}, &Entry::first);
    if (found == entries_.end() || found->first != pointer) return std::nullopt;
    return found->second;
}

void PointerLocations::Set(const Picking::PointerId pointer, const Picking::PointerLocation& location) {
    const auto found = std::ranges::lower_bound(entries_, pointer, {}, &Entry::first);
    if (found != entries_.end() && found->first == pointer) {
        found->second = location;
    } else {
        entries_.insert(found, {pointer, location});
    }
}

void PointerLocations::Remove(const Picking::PointerId pointer) {
    const auto found = std::ranges::lower_bound(entries_, pointer, {}, &Entry::first);
    if (found != entries_.end() && found->first == pointer) entries_.erase(found);
}

namespace {

using SystemResult = Base::Result<void, Kernel::KernelError>;
using Picking::PointerInput;

struct LoadPickingSettingsSystem final {
    static constexpr std::string_view kName = "LoadPickingSettings";
};
struct MapPointerInputSystem final {
    static constexpr std::string_view kName = "MapPointerInput";
};
struct UpdatePointerLocationsSystem final {
    static constexpr std::string_view kName = "UpdatePointerLocations";
};
struct StepPickingEventsSystem final {
    static constexpr std::string_view kName = "StepPickingEvents";
};
struct UpdatePickingInteractionSystem final {
    static constexpr std::string_view kName = "UpdatePickingInteraction";
};

// The mouse: the one pointer input's Messages are mapped to (input has one window, the main target).
constexpr Picking::PointerId kMouse{Picking::PointerId::Kind::Mouse, 0};

// What the author's settings file is read over (the engine's) and its asset id.
struct SettingsSource final {
    static constexpr bool kInSummary = false;
    PickingSettings engine;
    std::string asset;
};

// LoadPickingSettings' memory (a Local): the author's file asked for, and which of its values PickingSettings holds
// (the asset's revision: one more per reload).
struct SettingsLoad final {
    std::optional<Asset::Handle<PickingSettingsPatch>> handle;
    std::uint64_t revision = 0;
    // The attempt of the failed reload last told; 0: none.
    std::uint64_t toldReload = 0;
};

// The mouse as MapPointerInput left it: where the cursor is (none: never on the window, or it left), the modifiers
// of the last key event. UpdatePointerLocations reads it to take the mouse's place away once the cursor left.
struct MouseState final {
    static constexpr bool kInSummary = false;
    std::optional<Math::Vec2> position;
    Input::KeyModifiers modifiers{};
};

// Picking runs this frame: its settings are read and on.
bool Runs(const PickingSettings& settings, const PickingSettingsState& state) { return state.ready && settings.enabled; }

// ---- LoadPickingSettings

// The author's file (PickingOptions::settings) applied over the engine's into PickingSettings once it is loaded, and
// again after each reload (a new revision); PickingSettings is left as it is in between, so the author's own changes
// to it hold. Not loaded (yet, or it failed): picking does not run, its first failure told (no falling back to the
// engine's, PK-7). A reload that failed keeps the settings read before (world_asset keeps the value) and is told.
SystemResult LoadPickingSettings(Kernel::Res<SettingsSource> source, Kernel::Res<WorldAsset::AssetRequests> requests,
                                 Kernel::Res<WorldAsset::AssetView> assets, Kernel::Local<SettingsLoad> loadMemory,
                                 Kernel::ResMut<PickingSettings> settings, Kernel::ResMut<PickingSettingsState> state) {
    SettingsLoad& load = *loadMemory;
    const Asset::AssetId id(source->asset);
    if (!load.handle) load.handle = requests->Load<PickingSettingsPatch>(id);
    const Asset::Handle<PickingSettingsPatch>& handle = *load.handle;
    if (const PickingSettingsPatch* patch = assets->Get(handle)) {
        if (const std::uint64_t revision = assets->Revision(handle); revision != load.revision) {
            settings.Get() = ApplyPickingSettings(source->engine, *patch);
            load.revision = revision;
        }
        const std::vector<Asset::FailureRecord> reloads = assets->ReloadFailures();
        const auto reload = std::find_if(reloads.begin(), reloads.end(),
                                         [&id](const Asset::FailureRecord& record) { return record.id == id; });
        if (reload != reloads.end()) {
            if (load.toldReload != reload->attempt) {
                state.Get() = PickingSettingsState{
                    .ready = true,
                    .failure = Asset::AssetLoadFailure::Make(
                        reload->code, "the reload failed; the settings read before are kept", id.Text())};
                load.toldReload = reload->attempt;
            }
        } else if (!state.Read().ready || state.Read().failure) {
            state.Get() = PickingSettingsState{.ready = true, .failure = {}};
            load.toldReload = 0;
        }
        return {};
    }
    const Asset::AssetLoadFailure* failure = assets->Failure(handle);
    if (state.Read().ready || (failure != nullptr && !state.Read().failure)) {
        state.Get() = PickingSettingsState{.ready = false,
                                           .failure = failure != nullptr ? std::optional(*failure) : std::nullopt};
    }
    return {};
}

// ---- MapPointerInput

// One of input's mouse Messages of the frame. The alternatives are in the order of events that happened at the same
// time: the place first, then a press, then a key, then what cancels.
using InputMessage = std::variant<const Input::CursorMoved*, const Input::MouseButtonInput*, const Input::KeyboardInput*,
                                  const Input::CursorLeft*, const Input::KeyboardFocusLost*,
                                  const Input::InputEventsDropped*>;

struct TimedInput final {
    Time::TimePoint time{};
    InputMessage message;
};

template <class M>
void Collect(Kernel::MessageReader<M>& reader, std::vector<TimedInput>& out) {
    for (const M* message : reader.Read()) out.push_back({message->time, message});
}

template <class... F>
struct Overloaded final : F... {
    using F::operator()...;
};

std::optional<Picking::PointerButton> ButtonOf(const Input::MouseButton button) {
    switch (button) {
    case Input::MouseButton::Left: return Picking::PointerButton::Primary;
    case Input::MouseButton::Right: return Picking::PointerButton::Secondary;
    case Input::MouseButton::Middle: return Picking::PointerButton::Middle;
    case Input::MouseButton::Back:
    case Input::MouseButton::Forward: break; // Bevy skips them too (input.rs:172)
    }
    return std::nullopt;
}

// input's mouse Messages of the frame, merged by the time they happened (the types are read apart, IN-1), as the
// mouse's PointerInput. Read every frame; written only while picking runs with the default mapping.
SystemResult MapPointerInput(Kernel::MessageReader<Input::CursorMoved> moves,
                             Kernel::MessageReader<Input::MouseButtonInput> buttons,
                             Kernel::MessageReader<Input::KeyboardInput> keys,
                             Kernel::MessageReader<Input::CursorLeft> lefts,
                             Kernel::MessageReader<Input::KeyboardFocusLost> focusLosses,
                             Kernel::MessageReader<Input::InputEventsDropped> drops,
                             Kernel::Res<PickingSettings> settings, Kernel::Res<PickingSettingsState> settingsState,
                             Kernel::Res<Picking::PickingState> picking, Kernel::ResMut<MouseState> mouseState,
                             Kernel::MessageWriter<PointerInput> out) {
    std::vector<TimedInput> events;
    Collect(moves, events);
    Collect(buttons, events);
    Collect(keys, events);
    Collect(lefts, events);
    Collect(focusLosses, events);
    Collect(drops, events);
    std::stable_sort(events.begin(), events.end(), [](const TimedInput& a, const TimedInput& b) {
        if (a.time != b.time) return a.time < b.time;
        return a.message.index() < b.message.index();
    });

    const bool write = Runs(*settings, *settingsState) && settings->defaultInputMapping;
    // The drag the cancel key ends is the one picking left last frame (this frame's has not been stepped yet).
    const bool dragging = picking->IsDragging(kMouse);
    MouseState& mouse = mouseState.Get();
    const auto location = [&mouse] {
        return Picking::PointerLocation{Camera::kMainTarget, mouse.position.value_or(Math::Vec2{})};
    };
    const auto send = [&](const PointerInput::Action action, const Time::TimePoint time, const Math::Vec2 delta = {},
                          const Picking::PointerButton button = Picking::PointerButton::Primary) {
        if (!write) return;
        out.Send(PointerInput{.pointer = kMouse,
                              .location = location(),
                              .action = action,
                              .button = button,
                              .delta = delta,
                              .modifiers = mouse.modifiers,
                              .time = time});
    };
    // A focus loss, or events dropped (what was dropped is unknown: as a focus loss, IN-3).
    const auto lost = [&](const Time::TimePoint time) {
        mouse.modifiers = {};
        send(PointerInput::Action::Cancel, time);
    };
    for (const TimedInput& event : events) {
        std::visit(
            Overloaded{
                [&](const Input::CursorMoved* move) {
                    // The first place after none moves by nothing: it only puts the pointer there.
                    const Math::Vec2 delta = mouse.position ? move->position - *mouse.position : Math::Vec2{};
                    mouse.position = move->position;
                    send(PointerInput::Action::Move, event.time, delta);
                },
                [&](const Input::MouseButtonInput* press) {
                    mouse.position = press->position;
                    const std::optional<Picking::PointerButton> button = ButtonOf(press->button);
                    if (!button) return;
                    send(press->state == Input::ButtonState::Pressed ? PointerInput::Action::Press
                                                                     : PointerInput::Action::Release,
                         event.time, {}, *button);
                },
                [&](const Input::KeyboardInput* key) {
                    mouse.modifiers = key->modifiers;
                    const bool cancel = settings->cancelDragKey && key->keyCode == *settings->cancelDragKey &&
                                        key->state == Input::ButtonState::Pressed && !key->repeat;
                    if (cancel && dragging) send(PointerInput::Action::Cancel, event.time);
                },
                [&](const Input::CursorLeft* /*left*/) {
                    send(PointerInput::Action::Cancel, event.time);
                    mouse.position.reset();
                },
                [&](const Input::KeyboardFocusLost* /*lost*/) { lost(event.time); },
                [&](const Input::InputEventsDropped* /*dropped*/) { lost(event.time); },
            },
            event.message);
    }
    return {};
}

// ---- UpdatePointerLocations

// Each pointer's place after the frame's PointerInput (an author's among them); the mouse's taken away once the
// cursor left the window, while it is mapped from input.
SystemResult UpdatePointerLocations(Kernel::MessageReader<PointerInput> inputs, Kernel::Res<MouseState> mouse,
                                    Kernel::Res<PickingSettings> settings,
                                    Kernel::Res<PickingSettingsState> settingsState,
                                    Kernel::ResMut<PointerLocations> locations) {
    PointerLocations& places = locations.Get();
    for (const PointerInput* input : inputs.Read()) places.Set(input->pointer, input->location);
    const bool mapped = Runs(*settings, *settingsState) && settings->defaultInputMapping;
    if (mapped && !mouse->position) places.Remove(kMouse);
    return {};
}

// ---- StepPickingEvents

// One frame of picking: each event triggered at its target (up ChildOf where its type declares it), then written as
// a PickingMessage, in StepPicking's order (PK-9). While picking does not run, the inputs and hits are read and
// dropped (nothing is sent later) and the state stays as it was.
SystemResult StepPickingEvents(Kernel::MessageReader<PointerInput> inputReader,
                               Kernel::MessageReader<Picking::PointerHits> hitReader,
                               Kernel::Query<Kernel::Read<Kernel::ChildOf>> parents,
                               Kernel::Query<Kernel::Read<Picking::Pickable>> pickables,
                               Kernel::Res<PickingSettings> settings, Kernel::Res<PickingSettingsState> settingsState,
                               Kernel::ResMut<Picking::PickingState> state, Kernel::Commands commands,
                               Kernel::MessageWriter<Picking::PickingMessage> out) {
    std::vector<PointerInput> inputs;
    for (const PointerInput* input : inputReader.Read()) inputs.push_back(*input);
    std::vector<Picking::PointerHits> hits;
    for (const Picking::PointerHits* hit : hitReader.Read()) hits.push_back(*hit);
    if (!Runs(*settings, *settingsState)) return {};

    const Picking::EntityLookup lookup{
        .parentOf = [&parents](const Kernel::EntityId e) -> std::optional<Kernel::EntityId> {
            const Kernel::ChildOf* childOf = parents.Get<Kernel::ChildOf>(e);
            if (childOf == nullptr) return std::nullopt;
            return childOf->parent;
        },
        .pickableOf = [&pickables](const Kernel::EntityId e) -> std::optional<Picking::Pickable> {
            const Picking::Pickable* pickable = pickables.Get<Picking::Pickable>(e);
            if (pickable == nullptr) return std::nullopt;
            return *pickable;
        },
    };
    const std::vector<Picking::PickingEvent> events =
        Picking::StepPicking(state.Get(), {.inputs = inputs, .hits = hits, .lookup = lookup, .settings = settings->gestures});
    for (const Picking::PickingEvent& event : events) {
        std::visit([&commands](const auto& e) { commands.Trigger(e, e.target); }, event);
        out.Send(Picking::PickingMessage{event});
    }
    return {};
}

// ---- UpdatePickingInteraction

// PickingInteraction on the entities that carry it, from picking's state after this frame's step; written only when
// it changes, so a reader of Changed<PickingInteraction> sees only changes.
SystemResult UpdatePickingInteraction(Kernel::Query<Kernel::Write<PickingInteraction>> interactions,
                                      Kernel::Res<Picking::PickingState> state) {
    using State = PickingInteraction::State;
    const Picking::PickingState& picking = *state;
    interactions.ForEach([&picking](const Kernel::EntityId e, Kernel::Mut<PickingInteraction> interaction) {
        const State now = picking.IsPressed(e) ? State::Pressed
                          : picking.IsDirectlyHovered(e) ? State::Hovered
                                                         : State::None;
        if (interaction.Read().state != now) interaction.Get().state = now;
    });
    return {};
}

// Where a System of the module runs, in the schedule and stage of PickingOptions.
struct Place final {
    std::vector<Kernel::SetTarget> sets = {};
    std::vector<Kernel::OrderTarget> after = {};
    std::vector<Kernel::OrderTarget> before = {};
};

Kernel::SystemOptions At(std::string_view name, const PickingOptions& options, Place place) {
    Kernel::SystemOptions system;
    system.name = std::string(name);
    Kernel::Mount mount;
    mount.schedule = options.schedule;
    mount.stage = options.stage;
    mount.sets = std::move(place.sets);
    mount.after = std::move(place.after);
    mount.before = std::move(place.before);
    system.mounts.push_back(std::move(mount));
    return system;
}

// Every event of PickingEvent, under its own name: an event added to the variant is registered with it.
template <class... E>
void RegisterEvents(Kernel::Registrar& r, std::type_identity<std::variant<E...>> /*events*/) {
    (r.Event<E>({.name = std::string(E::kName)}), ...);
}

template <class T>
void PutIfAbsent(Kernel::World& world, T value) {
    if (world.Resource<T>() == nullptr) world.SetResource(std::move(value));
}

} // namespace

void WorldPickingModule::Build(Orchestration::WorldSetup& setup) {
    static const PickingOptions defaults{};
    const PickingOptions* given = setup.Options<PickingOptions>();
    const PickingOptions& options = given != nullptr ? *given : defaults;
    Kernel::Registrar& r = setup.Registrar();

    r.Resource<Picking::PickingState>({.name = "PickingState"});
    r.Resource<PickingSettings>({.name = "PickingSettings"});
    r.Resource<PickingSettingsState>({.name = "PickingSettingsState"});
    r.Resource<PointerLocations>({.name = "PointerLocations"});
    r.Resource<MouseState>({.name = "PickingMouseState"});
    r.Component<Picking::Pickable>({.name = "Pickable"});
    r.Component<PickingInteraction>({.name = "PickingInteraction"});
    r.Message<PointerInput>({.name = "PointerInput"});
    r.Message<Picking::PointerHits>({.name = "PointerHits"});
    r.Message<Picking::PickingMessage>({.name = "PickingMessage"});
    RegisterEvents(r, std::type_identity<Picking::PickingEvent>{});

    r.Set({.name = std::string(PickingInputSet::kName), .schedule = options.schedule, .after = {Input::InputSet{}}});
    r.Set({.name = std::string(PickingBackendSet::kName), .schedule = options.schedule, .after = {PickingInputSet{}}});
    r.Set({.name = std::string(PickingHoverSet::kName), .schedule = options.schedule, .after = {PickingBackendSet{}}});

    // The engine's settings: its own file, which writes every field.
    auto parsed = ParsePickingSettings(Detail::EngineSettingsText(), "world_picking/data/picking_settings.defaults.json");
    GYO_ASSERT(parsed.has_value() && "world_picking's own settings file is a valid gyo.picking_settings file");
    auto engine = CompletePickingSettings(*parsed);
    GYO_ASSERT(engine.has_value() && "world_picking's own settings file writes every field");

    if (!options.settings.empty()) {
        r.Resource<SettingsSource>({.name = "PickingSettingsSource"});
        r.AddSystem<&LoadPickingSettings>(At(LoadPickingSettingsSystem::kName, options, {.before = {PickingInputSet{}}}));
    }
    r.AddSystem<&MapPointerInput>(At(MapPointerInputSystem::kName, options, {.sets = {PickingInputSet{}}}));
    r.AddSystem<&UpdatePointerLocations>(
        At(UpdatePointerLocationsSystem::kName, options, {.after = {PickingInputSet{}}, .before = {PickingBackendSet{}}}));
    r.AddSystem<&StepPickingEvents>(At(StepPickingEventsSystem::kName, options, {.sets = {PickingHoverSet{}}}));
    r.AddSystem<&UpdatePickingInteraction>(
        At(UpdatePickingInteractionSystem::kName, options, {.sets = {PickingHoverSet{}}, .after = {StepPickingEventsSystem{}}}));

    setup.Prepare([settings = std::move(engine).value(), asset = options.settings](
                      Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        PutIfAbsent(world, Picking::PickingState{});
        PutIfAbsent(world, PointerLocations{});
        PutIfAbsent(world, MouseState{});
        // Without an author's file the engine's settings run from the first frame (ones the author put before stay);
        // the state and the source follow the options.
        PutIfAbsent(world, settings);
        world.SetResource(PickingSettingsState{.ready = asset.empty(), .failure = {}});
        if (!asset.empty()) world.SetResource(SettingsSource{settings, asset});
        return {};
    });
}

} // namespace GYO::Engine::WorldPicking
