#pragma once

// world_picking (docs/architecture/target/v2/picking.zh-Hant.md, section World end): picking's World end, in the
// World the pointer is used in (default=no). It registers picking's PickingState, Pickable, PointerInput,
// PointerHits, PickingMessage and the pointer events, and its own PickingSettings, PickingSettingsState,
// PickingSwitch, PointerLocations and PickingInteraction; declares four public sets, in this order after input's
// InputSet (Bevy's PickingSystems: Input, PostInput, Backend, Hover), and mounts, in PickingOptions::schedule / stage:
//
// - LoadPickingSettings (before PickingInputSet; mounted only with PickingOptions::settings): the author's file applied
//   over the engine's into PickingSettings once it is loaded and again each time it is reloaded; why it did not load,
//   or why a reload failed (the settings read before are kept), into PickingSettingsState. Until it is read picking
//   does not run (no falling back to the engine's, PK-7).
// - UpdatePickingRun (before PickingInputSet, after LoadPickingSettings): whether picking runs this frame (settings
//   read and PickingSwitch on), and whether it starts or stops on it, taken once for every System of the frame; a
//   PickingSwitch changed later in the frame counts from the next.
// - MapPointerInput (PickingInputSet; mounted only with PickingOptions::defaultInputMapping): input's mouse Messages of
//   the frame, merged by the time they happened, as the mouse's PointerInput (PointerId Mouse 0, kMainTarget).
//   CursorLeft is a Leave; KeyboardFocusLost and InputEventsDropped cancel the mouse; the cancel key is a CancelDrag.
//   Writes nothing while picking does not run, and nothing for a mouse not on the window; the frame picking runs
//   again, first where the mouse is now (a Move by nothing), or a Leave when it left meanwhile. An author's
//   PointerInput writers are in this set too.
// - UpdatePointerLocations (PickingPostInputSet): where each pointer is after this frame's PointerInput, for the
//   backends; a pointer has none after a Leave. While picking does not run the inputs are dropped here too.
// - UpdatePointerRays (PickingPostInputSet, after UpdatePointerLocations): PointerRays made again from the pointers'
//   places and the cameras as last drawn; while picking does not run there are none (a backend has nothing to do).
// - StepPickingEvents (PickingHoverSet): Picking::StepPicking on the frame's PointerInput and PointerHits, each event
//   triggered at its target (going up ChildOf where its type declares it), then written as a PickingMessage, both in
//   the order StepPicking returned them. While picking does not run (not ready, or PickingSwitch off) the inputs and
//   hits are read and dropped: nothing is sent later. The frame it stops, each pointer that is somewhere is cancelled
//   (Picking::CancelPointers: its drags end, its presses are forgotten, its hover is left), so nothing stays pressed
//   or hovered meanwhile.
// - UpdatePickingInteraction (PickingHoverSet, after StepPickingEvents): PickingInteraction on the entities that
//   carry it, written only when its value changes.
//
// A backend mounts its System with BackendMount. The World needs input, camera (with transform), world_asset (with a
// settings file) and the ChildOf relationship (the Kernel's).

#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/kernel/Declarations.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/math/geometry/Ray.hpp"
#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/picking/Pointer.hpp"
#include "engine/world_asset/AuthorOverlay.hpp"
#include "engine/world_picking/PickingSettings.hpp"

namespace GYO::Engine::WorldPicking {

// WorldDescription::options; none given: the default skeleton (Main / PreUpdate).
struct PickingOptions final {
    std::string schedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string stage = std::string(Orchestration::DefaultSchedules::preUpdate);
    // MapPointerInput writes the mouse's PointerInput from input's Messages; off: it is not mounted, the author writes
    // every PointerInput (as world_ui's UiOptions::defaultInputMapping).
    bool defaultInputMapping = true;
    // The asset id of the author's "gyo.picking_settings" file (PickingSettingsLoader, asset type
    // "picking_settings"): the fields it writes replace the engine's. Empty: the engine's.
    std::string settings;
};

// Whether picking runs (Bevy's PickingSettings::is_enabled, lib.rs:308-351). No file writes it: a reload of the
// settings does not undo it. Off: picking reads its inputs and hits and drops them, and the frame it goes off cancels
// every pointer (see StepPickingEvents above).
struct PickingSwitch final {
    static constexpr bool kInSummary = false;
    bool enabled = true;
};

// Whether PickingSettings is what picking runs with: EngineOnly without PickingOptions::settings; with it, Ready once
// the author's file is read (ReloadFailed after a reload that failed: the settings read before are kept), Failed when
// it cannot be read (picking does not run, no falling back to the engine's, PK-7).
using PickingSettingsState = WorldAsset::AuthorOverlayState<PickingSettings>;

// Where each pointer is after this frame's PointerInput (Bevy's PointerLocation on the pointer entity), for the
// backends. A pointer has a place from its first input on, and none after a Leave.
class PointerLocations final {
public:
    static constexpr bool kInSummary = false;
    using Entry = std::pair<Picking::PointerId, Picking::PointerLocation>;

    [[nodiscard]] std::optional<Picking::PointerLocation> Of(Picking::PointerId pointer) const;
    // Every pointer with a place, by id.
    [[nodiscard]] std::span<const Entry> All() const noexcept { return entries_; }

    void Set(Picking::PointerId pointer, const Picking::PointerLocation& location);
    void Remove(Picking::PointerId pointer);

private:
    std::vector<Entry> entries_; // sorted by id
};

// A ray from each pointer through each camera it is on (Bevy's RayMap, backend.rs:284-344), for the ray backends.
// UpdatePointerRays makes them again each frame: for every pointer with a place and every camera that is active, valid,
// on the pointer's target and has the pointer in its logical viewport (left and top edges in, right and bottom out),
// the ray of Camera::ViewportToWorld at the pointer: it starts on the near plane, its direction is normalized and its
// length is the distance to the far plane along it. A camera the conversion fails for has none; while picking does not
// run there are none. An author's ray (a camera drawn into a texture shown on a screen in the world) is Set after
// PickingPostInputSet and before PickingBackendSet, under the same rules; it replaces the one of the same pointer and
// camera, and goes with the next frame's.
class PointerRays final {
public:
    static constexpr bool kInSummary = false;
    struct Entry final {
        Picking::PointerId pointer;
        Kernel::EntityId camera = 0;
        Math::Ray ray{};    // direction of length 1
        float length = 0.0F; // from the near plane to the far plane, along ray; infinite for no far plane
    };

    // Every ray, by (pointer, camera).
    [[nodiscard]] std::span<const Entry> All() const noexcept { return entries_; }

    // ray's direction is normalized here (it must not be zero).
    void Set(Picking::PointerId pointer, Kernel::EntityId camera, const Math::Ray& ray,
             float length = std::numeric_limits<float>::infinity());
    void Clear() noexcept { entries_.clear(); }

private:
    std::vector<Entry> entries_; // sorted by (pointer, camera)
};

// Bevy's PickingInteraction (hover.rs), a component kept on the entities that carry it. Pressed: a button of some
// pointer was pressed on it and is still held, wherever the pointer is now; else Hovered: some pointer is on it
// itself; else None. A struct around the enum: an enum cannot say it is out of the World summary.
struct PickingInteraction final {
    static constexpr bool kInSummary = false; // from local input
    enum class State : std::uint8_t { None, Hovered, Pressed };
    State state = State::None;
    friend bool operator==(const PickingInteraction&, const PickingInteraction&) = default;
};

// The public sets, chained in PickingOptions::schedule (Bevy's PickingSystems).
struct PickingInputSet final : Kernel::SetLabel { // MapPointerInput; an author's PointerInput writers
    static constexpr std::string_view kName = "PickingInputSet";
};
struct PickingPostInputSet final : Kernel::SetLabel { // UpdatePointerLocations, UpdatePointerRays
    static constexpr std::string_view kName = "PickingPostInputSet";
};
struct PickingBackendSet final : Kernel::SetLabel { // the backends (BackendMount) write PointerHits
    static constexpr std::string_view kName = "PickingBackendSet";
};
struct PickingHoverSet final : Kernel::SetLabel { // the events and PickingInteraction
    static constexpr std::string_view kName = "PickingHoverSet";
};

// The PickingOptions the World was given, or the defaults (Main / PreUpdate) when none.
[[nodiscard]] const PickingOptions& PickingOptionsOf(const Orchestration::WorldSetup& setup);
// Where a backend System runs: PickingOptions' schedule and stage, in PickingBackendSet (Bevy's
// .in_set(PickingSystems::Backend)). The caller may add before / after.
[[nodiscard]] Kernel::Mount BackendMount(const Orchestration::WorldSetup& setup);

class WorldPickingModule final : public Orchestration::Module {
public:
    WorldPickingModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::WorldPicking
