#pragma once

// world_ui (docs/architecture/target/v2/ui.zh-Hant.md, section 4.6): the World end of ui, in the World the UI lives
// in (source side; default=no). It registers ui's UiRoot, UiBindings, UiRootState (UiRoot brings it), the element
// entities' UiNode, UiNodeReads, UiComputedNode, UiListItems, UiListRow and UiEditing, the Message UiAction and the
// Resources UiInput and UiText,
// declares the public set UiSet and mounts, in it:
//
// - MapUiInput (UiOptions::inputSchedule / inputStage, Main / PreUpdate, after input's InputSet): input's Messages and
//   state -> UiInput, the default key mapping (Tab / Shift+Tab, arrows, Enter, Escape; while a field is edited the
//   edit keys, Ctrl or Command + A / V). Not mounted with UiOptions::defaultInputMapping off: the author writes
//   UiInput (AGENTS §1.10: a convenient default that does not bind the author).
// - SyncUiNodes (same stage, before UpdateUi) and SyncUiNodesForLayout (the compose stage, before LayoutUiNodes):
//   each root's canvas spawned as element entities under it (ExclusiveWorld: now, so the Systems after it in the stage
//   read them), spawned again whole when the document or the canvas changes, each list's rows at its binding's length.
// - UpdateUi (same stage, after MapUiInput): each root's input in its camera's viewport on its element entities
//   (Ui::InteractUiNodes: the focus, the slider held and the pressed element in UiRootState, the edit as UiEditing on
//   the field), its actions as UiAction naming the element entity (Bevy's UiSystems::Focus runs in PreUpdate too, so
//   an author's Update reads this frame's actions).
// - LayoutUiNodes (UiOptions::composeSchedule / composeStage, Main / PostUpdate, after camera's UpdateSet): each root's
//   camera and viewport, fonts into UiText, where each element is and what it reads (Ui::LayoutUiNodes, the same-frame
//   query an author's System may ask too; one resolution) into its UiComputedNode and UiNodeReads, the elements laid
//   out in draw order (UiRootState::stack) and those left out into the root's state.
// - ComposeUi (same stage, after LayoutUiNodes): each root's draw list from its element entities in draw order (glyphs
//   drawn into the atlas, as Bevy's text_system does in the main world), the pictures requested, input's
//   TextInputRequest while a field is edited.
//
// UiInput's pointer is in logical pixels of the window (as input's CursorPosition); UpdateUi turns it into each root's
// viewport pixels. Its writer overwrites it whole every frame (its "pressed" flags are this frame's; UpdateUi does not
// clear them): an author who turns the default mapping off writes it in PreUpdate, before UiSet. It goes to every
// root that accepts input; roots do not occlude each other (routing between roots is the author's, ui.zh-Hant.md 3).
// A failure of a root goes into its UiRootState; no System returns an error for it (E2: that root, not the World,
// O-11).
//
// The World needs input, window, camera and world_asset (all carried by default).

#include <string>
#include <string_view>

#include "engine/kernel/Declarations.hpp"
#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Engine::WorldUi {

// WorldDescription::options; none given: the default skeleton.
struct UiOptions final {
    std::string inputSchedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string inputStage = std::string(Orchestration::DefaultSchedules::preUpdate);
    std::string composeSchedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string composeStage = std::string(Orchestration::DefaultSchedules::postUpdate);
    // MapUiInput writes UiInput from input's Messages; off: the author writes it.
    bool defaultInputMapping = true;
};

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
