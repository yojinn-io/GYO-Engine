#pragma once

// world_ui (docs/architecture/target/v2/ui.zh-Hant.md, section 4.6): the World end of ui, in the World the UI lives
// in (source side; default=no). It registers ui's UiRoot, UiBindings, UiRootState (UiRoot brings it), the element
// entities' UiNode, UiNodeReads, UiComputedNode, UiListItems, UiListRow and UiEditing, the Message UiAction and the
// Resources UiInput, UiText, UiAppearance, UiAppearanceState, UiPointerDefaults and UiPointerDefaultsState,
// declares the public set UiSet and mounts, in it:
//
// - LoadUiAppearance and LoadUiPointerDefaults (UiOptions::inputSchedule / inputStage, before UpdateUi; each mounted
//   only with UiOptions::appearance / pointerDefaults; world_asset's LoadAuthorOverlay): the author's file applied
//   over the engine's into UiAppearance / UiPointerDefaults once it is loaded and again each time it is reloaded; why
//   it did not load, or why a reload failed (the values read before are kept), into the state (Design Invariant
//   UI-11: no falling back to the engine's). Until both are usable no root is laid out and no input is taken.
// - MapUiInput (UiOptions::inputSchedule / inputStage, Main / PreUpdate, after input's InputSet): input's Messages and
//   state -> UiInput (the keys only: the pointer comes from picking), the default key mapping (Tab / Shift+Tab, arrows, Enter, Escape; while a field is edited the
//   edit keys, Ctrl or Command + A / V). Not mounted with UiOptions::defaultInputMapping off: the author writes
//   UiInput (AGENTS §1.10: a convenient default that does not bind the author).
// - SyncUiNodes (same stage, before UpdateUi) and SyncUiNodesForLayout (the compose stage, before LayoutUi):
//   each root's canvas spawned as element entities under it (ExclusiveWorld: now, so the Systems after it in the stage
//   read them), spawned again whole when the document or the canvas changes, each list's rows at its binding's length.
//   An element that wrote "pickable": false, and everything under it (the rows a list grows later too), is spawned
//   with picking's Pickable that neither hovers nor blocks.
// - CollectUiPointer (same stage, after MapUiInput; on picking's stage after PickingHoverSet): this frame's
//   PickingMessage, each event given to the first interactive element up its target's ChildOf path and to that
//   element's root, the position in that root's viewport; a slider pressed and still held is captured
//   (Picking::Capture). Kept for UpdateUi in UiPointerFrames (two Systems: one would pass the Kernel's parameter limit).
// - UpdateUi (same stage, after CollectUiPointer): each root's keys and pointer events in its camera's viewport on
//   its element entities (Ui::InteractUiNodes: the focus, whether it is shown and the button Enter acted on in
//   UiRootState, held and hovered read from picking, the edit as UiEditing on the field), its actions as UiAction
//   naming the element entity (Bevy's UiSystems::Focus runs in PreUpdate too, so an author's Update reads this
//   frame's actions).
// - LayoutUi (UiOptions::composeSchedule / composeStage, Main / PostUpdate, after camera's UpdateSet): each root's
//   camera and viewport, fonts into UiText, where each element is and what it reads (Ui::LayoutUiNodes, the same-frame
//   query an author's System may ask too; one resolution) into its UiComputedNode and UiNodeReads, the elements laid
//   out in draw order (UiRootState::stack) and those left out into the root's state.
// - ComposeUi (same stage, after LayoutUi): each root's draw list from its element entities in draw order, with
//   picking's hover and press (no hover on a canvas whose focus follows the pointer) (glyphs
//   drawn into the atlas, as Bevy's text_system does in the main world), the pictures requested, input's
//   TextInputRequest while a field is edited.
//   A root none of whose inputs changed keeps its layout and draw list (Design Invariant UI-20): UiComputedNode,
//   UiNodeReads and UiRootState are world_ui's to write, and what another System does to them may stay.
//
// Not in UiSet, picking's UI backend (Bevy's ui_picking):
//
// - PickUiNodes (WorldPicking::PickingOptions::schedule / stage, in PickingBackendSet; on the input stage after
//   SyncUiNodes and before UpdateUi, on the compose stage only after ComposeUi): for each pointer with a place, the
//   elements under it of the roots that take input, were drawn and are on a camera on its render target, from the
//   layout last drawn (UiComputedNode, UiRootState::stack), as PointerHits: one per camera and root order, the element
//   drawn on top first. The only hit test of the UI: the interaction reads picking's events from these hits.
//
// UiAppearance (ui's, what documents do not write) is the engine's (data/ui_appearance.defaults.json, carried in the
// program) from the first frame, or the author's file over it once that is read; until then UpdateUi leaves every root
// out (no input) and LayoutUi lays none out, on no camera (so ComposeUi draws none). The author may change UiAppearance at any time; the next frame
// draws with it.
//
// UiInput's pointer is in logical pixels of the window (as input's CursorPosition); UpdateUi turns it into each root's
// viewport pixels. Its writer overwrites it whole every frame (its "pressed" flags are this frame's; UpdateUi does not
// clear them): an author who turns the default mapping off writes it in PreUpdate, before UiSet. It goes to every
// root that accepts input; roots do not occlude each other (routing between roots is the author's, ui.zh-Hant.md 3).
// A failure of a root goes into its UiRootState; no System returns an error for it (E2: that root, not the World,
// O-11).
//
// The World needs input, window, camera, world_asset (carried by default) and world_picking.

#include <optional>
#include <string>
#include <string_view>

#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/kernel/Declarations.hpp"
#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/ui/UiAppearance.hpp"
#include "engine/ui/UiPointerDefaults.hpp"
#include "engine/world_asset/AuthorOverlay.hpp"

namespace GYO::Engine::WorldUi {

// WorldDescription::options; none given: the default skeleton.
struct UiOptions final {
    std::string inputSchedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string inputStage = std::string(Orchestration::DefaultSchedules::preUpdate);
    std::string composeSchedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string composeStage = std::string(Orchestration::DefaultSchedules::postUpdate);
    // MapUiInput writes UiInput from input's Messages; off: the author writes it.
    bool defaultInputMapping = true;
    // The asset id of the author's appearance file (ui's UiAppearanceLoader, asset type "ui_appearance"): the fields it
    // writes replace the engine's. Empty: the engine's.
    std::string appearance;
    // The asset id of the author's ui_pointer file (ui's UiPointerDefaultsLoader, asset type "ui_pointer"): what a
    // document's pointer fields are when it does not write them; the fields it writes replace the engine's. Empty:
    // the engine's (data/ui_pointer.defaults.json).
    std::string pointerDefaults;
};

// Whether UiAppearance is what the roots are drawn with: EngineOnly without UiOptions::appearance; with it, Ready
// once the author's file is read (ReloadFailed after a reload that failed: the appearance read before is kept),
// Failed when it cannot be read (the roots stay out, no falling back to the engine's, UI-11).
using UiAppearanceState = WorldAsset::AuthorOverlayState<Ui::UiAppearance>;

// Whether UiPointerDefaults is what the roots read, as UiAppearanceState for UiOptions::pointerDefaults: until it is
// usable UpdateUi takes no input (it still reads the frame's pointer events, so none is acted on late).
using UiPointerDefaultsState = WorldAsset::AuthorOverlayState<Ui::UiPointerDefaults>;

// The public set (Bevy's UiSystems): in both schedules.
struct UiSet final : Kernel::SetLabel {
    static constexpr std::string_view kName = "UiSystems";
};

class WorldUiModule final : public Orchestration::Module {
public:
    WorldUiModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::WorldUi
