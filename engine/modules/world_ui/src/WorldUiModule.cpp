#include "engine/world_ui/WorldUiModule.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <type_traits>
#include <variant>
#include <vector>

#include "engine/base/Result.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/input/Input.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/base/Assert.hpp"
#include "engine/picking/Events.hpp"
#include "engine/picking/Hits.hpp"
#include "engine/picking/PickingState.hpp"
#include "engine/picking/Pointer.hpp"
#include "engine/ui/UiAppearance.hpp"
#include "engine/ui/UiAppearanceLoader.hpp"
#include "engine/ui/UiDocumentCodec.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiPointerDefaults.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/window/Window.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_picking/WorldPickingModule.hpp"

#include "AppearanceText.hpp"
#include "PointerDefaultsText.hpp"

namespace GYO::Engine::WorldUi {

namespace {

struct MapUiInputSystem final {
    static constexpr std::string_view kName = "MapUiInput";
};
struct SyncUiNodesSystem final {
    static constexpr std::string_view kName = "SyncUiNodes";
};
struct SyncUiNodesForLayoutSystem final {
    static constexpr std::string_view kName = "SyncUiNodesForLayout";
};
struct UpdateUiSystem final {
    static constexpr std::string_view kName = "UpdateUi";
};
struct CollectUiPointerSystem final {
    static constexpr std::string_view kName = "CollectUiPointer";
};
struct LayoutUiSystem final {
    static constexpr std::string_view kName = "LayoutUi";
};
struct ComposeUiSystem final {
    static constexpr std::string_view kName = "ComposeUi";
};
struct LoadUiAppearanceSystem final {
    static constexpr std::string_view kName = "LoadUiAppearance";
};
struct LoadUiPointerDefaultsSystem final {
    static constexpr std::string_view kName = "LoadUiPointerDefaults";
};

struct PickUiNodesSystem final {
    static constexpr std::string_view kName = "PickUiNodes";
};


// MapUiInput's memory between frames (a Local: nothing of the World's): whether the input method was composing when
// the last frame ended (a key pressed while it composes is the input method's, UI-5).
struct UiInputMapState final {
    bool composing = false;
};

// ComposeUi's memory (a Local): the text input request world_ui last wrote, so it writes only when its own wish
// changes and does not overwrite another writer's (ImGui's) every frame (IN-4).
struct UiRequestState final {
    std::optional<Input::TextInputRequest> written;
};

using SystemResult = Base::Result<void, Kernel::KernelError>;

const UiOptions& OptionsOf(const UiOptions* given) {
    static const UiOptions defaults{};
    return given != nullptr ? *given : defaults;
}

Ui::UiRootState StateFromRoot(const Ui::UiRoot&) { return Ui::UiRootState{}; }

// ---- MapUiInput

// One input event of the frame, in the order the events happened.
struct TimedEvent final {
    Time::TimePoint time{};
    // 0: a key, 1: a composition, 2: a commit. Keys first at the same time: a key that comes with a commit was
    // pressed while the input method still composed.
    int rank = 0;
    const Input::KeyboardInput* key = nullptr;
    const Input::TextComposition* composition = nullptr;
    const Input::TextCommitted* commit = nullptr;
};

using EditingQuery = Kernel::Query<Kernel::Read<Ui::UiEditing>>;

// A text field of some root is being edited.
bool AnyEditing(EditingQuery& editing) {
    bool any = false;
    editing.ForEach([&any](Kernel::EntityId, const Ui::UiEditing&) { any = true; });
    return any;
}

void MapKey(const Input::KeyboardInput& key, const bool editing, const Window::Clipboard* clipboard, Ui::UiInput& out) {
    using Input::KeyCode;
    const bool shift = key.modifiers.Has(Input::KeyModifier::Shift);
    // The shortcut modifier: Control (Windows, Linux) or Command (macOS); both are taken, so no platform is chosen here.
    const bool shortcut = key.modifiers.Has(Input::KeyModifier::Control) || key.modifiers.Has(Input::KeyModifier::Super);
    const auto edit = [&out](const Ui::UiTextInputKind kind, std::string text = {}) {
        out.text.push_back(Ui::UiTextInput{kind, std::move(text), -1});
    };
    switch (key.keyCode) {
    case KeyCode::Tab:
        if (key.repeat) return;
        (shift ? out.focusPreviousPressed : out.focusNextPressed) = true;
        return;
    case KeyCode::ArrowUp:
        out.focusPreviousPressed = true;
        return;
    case KeyCode::ArrowDown:
        out.focusNextPressed = true;
        return;
    case KeyCode::ArrowLeft:
        if (editing) {
            edit(Ui::UiTextInputKind::MoveLeft);
        } else {
            out.adjustPreviousPressed = true;
        }
        return;
    case KeyCode::ArrowRight:
        if (editing) {
            edit(Ui::UiTextInputKind::MoveRight);
        } else {
            out.adjustNextPressed = true;
        }
        return;
    case KeyCode::Enter:
    case KeyCode::NumpadEnter:
        if (!key.repeat) out.activatePressed = true;
        return;
    case KeyCode::Escape:
        if (!key.repeat) out.cancelPressed = true;
        return;
    default: break;
    }
    if (!editing) return;
    switch (key.keyCode) {
    case KeyCode::Backspace: edit(Ui::UiTextInputKind::Backspace); return;
    case KeyCode::Delete: edit(Ui::UiTextInputKind::Delete); return;
    case KeyCode::Home: edit(Ui::UiTextInputKind::MoveHome); return;
    case KeyCode::End: edit(Ui::UiTextInputKind::MoveEnd); return;
    default: break;
    }
    // Shortcuts follow the layout's character (an AZERTY A is where a QWERTY Q is).
    const char32_t character = key.character;
    if (shortcut && (character == U'a' || character == U'A')) {
        edit(Ui::UiTextInputKind::SelectAll);
    } else if (shortcut && (character == U'v' || character == U'V') && clipboard != nullptr && !clipboard->text.empty()) {
        edit(Ui::UiTextInputKind::Insert, clipboard->text);
    }
}

// The default mapping (UI-6): input's keyboard and text Messages of the frame, merged by the time they happened (the
// types are read apart and their order is not kept, IN-1) -> UiInput. The pointer is picking's (UpdateUi).
SystemResult MapUiInput(Kernel::MessageReader<Input::KeyboardInput> keys,
                        Kernel::MessageReader<Input::TextComposition> compositions,
                        Kernel::MessageReader<Input::TextCommitted> commits, Kernel::Res<Window::Clipboard> clipboard,
                        EditingQuery editing, Kernel::Local<UiInputMapState> memory,
                        Kernel::ResMut<Ui::UiInput> out) {
    std::vector<TimedEvent> events;
    for (const Input::KeyboardInput* key : keys.Read()) {
        if (key->state == Input::ButtonState::Pressed) events.push_back({key->time, 0, key, nullptr, nullptr});
    }
    for (const Input::TextComposition* c : compositions.Read()) events.push_back({c->time, 1, nullptr, c, nullptr});
    for (const Input::TextCommitted* c : commits.Read()) events.push_back({c->time, 2, nullptr, nullptr, c});
    std::stable_sort(events.begin(), events.end(), [](const TimedEvent& a, const TimedEvent& b) {
        if (a.time != b.time) return a.time < b.time;
        return a.rank < b.rank;
    });

    const bool edited = AnyEditing(editing);
    const Window::Clipboard* paste = &*clipboard;
    Ui::UiInput input;
    bool composing = memory->composing;
    for (const TimedEvent& event : events) {
        if (event.composition != nullptr) {
            composing = !event.composition->text.empty();
            input.text.push_back(Ui::UiTextInput{Ui::UiTextInputKind::Composition, event.composition->text,
                                                 event.composition->cursorByte});
        } else if (event.commit != nullptr) {
            composing = false;
            input.text.push_back(Ui::UiTextInput{Ui::UiTextInputKind::Insert, event.commit->text, -1});
        } else if (!composing) {
            // A key while the input method composes is the input method's (its Enter commits, its Escape cancels).
            MapKey(*event.key, edited, paste, input);
        }
    }
    memory->composing = composing;
    out.Get() = std::move(input);
    return {};
}

// ---- UpdateUi and ComposeUi

struct CameraView final {
    Kernel::EntityId entity{};
    const Camera::ComputedCamera* computed = nullptr;
};

using CameraQuery = Kernel::Query<Kernel::Read<Camera::Camera>, Kernel::Read<Camera::ComputedCamera>>;
using TargetQuery = Kernel::Query<Kernel::Read<Camera::CameraTarget>>;

// The camera a root is laid out in: its own, or the active camera on target 0 with the largest (order, entity)
// (Bevy's DefaultUiCamera, bevy_ui/src/ui_node.rs:3471-3490). None when that camera is not valid.
std::optional<CameraView> CameraOf(const Ui::UiRoot& root, CameraQuery& cameras, TargetQuery& targets) {
    std::optional<CameraView> chosen;
    if (root.camera) {
        const Camera::Camera* camera = cameras.Get<Camera::Camera>(*root.camera);
        const Camera::ComputedCamera* computed = cameras.Get<Camera::ComputedCamera>(*root.camera);
        if (camera != nullptr && computed != nullptr) chosen = CameraView{*root.camera, computed};
    } else {
        std::int32_t bestOrder = 0;
        cameras.ForEach([&](const Kernel::EntityId id, const Camera::Camera& camera, const Camera::ComputedCamera& computed) {
            if (!camera.active) return;
            const Camera::CameraTarget* target = targets.Get<Camera::CameraTarget>(id);
            if (target != nullptr && target->id != 0) return;
            if (!chosen || camera.order > bestOrder || (camera.order == bestOrder && id > chosen->entity)) {
                chosen = CameraView{id, &computed};
                bestOrder = camera.order;
            }
        });
    }
    if (!chosen || !chosen->computed->valid || chosen->computed->viewport.size.x <= 0 ||
        chosen->computed->viewport.size.y <= 0) {
        return std::nullopt;
    }
    return chosen;
}

// The document a root shows this frame; null while its asset is not loaded.
std::shared_ptr<const Ui::UiDocument> DocumentOf(const Ui::UiDocumentRef& document, const WorldAsset::AssetView& assets) {
    if (const auto* held = std::get_if<std::shared_ptr<const Ui::UiDocument>>(&document)) return *held;
    if (const auto* handle = std::get_if<Asset::Handle<Ui::UiAsset>>(&document)) {
        const Ui::UiAsset* asset = assets.Get(*handle);
        if (asset != nullptr) return asset->document;
    }
    return nullptr;
}

void SetViewport(const CameraView& camera, Ui::UiRootState& state) {
    const Camera::Viewport& viewport = camera.computed->viewport;
    state.camera = camera.entity;
    state.viewportPosition = {static_cast<float>(viewport.position.x), static_cast<float>(viewport.position.y)};
    state.viewport = {static_cast<float>(viewport.size.x), static_cast<float>(viewport.size.y)};
    state.scaleFactor = camera.computed->scaleFactor;
}

Ui::UiBindingTable BindingsOf(Kernel::Query<Kernel::Read<Ui::UiBindings>>& bindings, const Kernel::EntityId id) {
    const Ui::UiBindings* found = bindings.Get<Ui::UiBindings>(id);
    return found != nullptr ? found->Table() : Ui::UiBindingTable{};
}

using ChildrenQuery = Kernel::Query<Kernel::Read<Kernel::Children>>;
using NodesQuery = Kernel::Query<Kernel::Read<Ui::UiNode>>;
using RowsQuery = Kernel::Query<Kernel::Read<Ui::UiListRow>>;
using ListItemsQuery = Kernel::Query<Kernel::Read<Ui::UiListItems>>;
using EditCommands = Kernel::CommandsFor<Kernel::Inserts<Ui::UiEditing>, Kernel::Removes<Ui::UiEditing>>;

using ParentsQuery = Kernel::Query<Kernel::Read<Kernel::ChildOf>>;
using BoundsQuery = Kernel::Query<Kernel::Read<Ui::UiComputedNode>>;

// The interactive element entity an entity is or is under: start, then its ancestors along ChildOf, the first whose
// element takes the pointer (Bevy's propagation up to the button); none when it is in no root or under no such element.
std::optional<Kernel::EntityId> InteractiveOf(const Kernel::EntityId start, NodesQuery& nodes, ParentsQuery& parents) {
    std::optional<Kernel::EntityId> at = start;
    // ChildOf may hold a cycle: no more steps than there are entities walked (picking's path stops the same way).
    std::unordered_set<Kernel::EntityId> seen;
    while (at && seen.insert(*at).second) {
        const Ui::UiNode* node = nodes.Get<Ui::UiNode>(*at);
        if (node == nullptr) return std::nullopt;  // left the root's elements (the root itself, or none)
        if (Ui::IsInteractive(node->element->type)) return at;
        const Kernel::ChildOf* parent = parents.Get<Kernel::ChildOf>(*at);
        at = parent != nullptr ? std::optional<Kernel::EntityId>(parent->parent) : std::nullopt;
    }
    return std::nullopt;
}

// The interactive elements pressed by some pointer (they, or an element under them; picking's IsPressed): what a
// slider follows and what is drawn pressed. Read after this frame's picking ran.
std::unordered_set<Kernel::EntityId> HeldElements(NodesQuery& nodes, ParentsQuery& parents,
                                                  const Picking::PickingState& picking) {
    std::unordered_set<Kernel::EntityId> held;
    nodes.ForEach([&](const Kernel::EntityId id, const Ui::UiNode&) {
        if (!picking.IsPressed(id)) return;
        if (const std::optional<Kernel::EntityId> element = InteractiveOf(id, nodes, parents)) held.insert(*element);
    });
    return held;
}

// The frame's pointer as each root takes it (CollectUiPointer -> UpdateUi; world_ui's own, a Resource only because two
// Systems share it).
struct UiPointerFrames final {
    static constexpr bool kInSummary = false;
    // A root not in roots had no event this frame: it takes this (a press elsewhere, a cancelled drag).
    Ui::UiPointerFrame none;
    std::unordered_map<Kernel::EntityId, Ui::UiPointerFrame> roots;
    // The sliders held once the last frame's picking ran: a release of this frame on one is its last move (picking
    // lets the capture go before it moves a pointer released in the same frame).
    std::unordered_set<Kernel::EntityId> heldSliders;
};

// What each root was last laid out and drawn with: while none of it changes the root keeps its layout and draw list
// (Design Invariant UI-20). By root (Unity's unit, not Bevy's node): the bindings are on the root, and which element
// reads which is kept nowhere. world_ui's own, a Resource as UiPointerFrames is.
struct UiReuse final {
    static constexpr bool kInSummary = false;
    // UiText's Id and FontRevision.
    using Fonts = std::pair<std::uint64_t, std::uint64_t>;
    // What a layout reads: the document (held: a new one could be put at a freed one's address) and canvas, the
    // viewport's size, the fonts, the revisions of the bindings and of the tree.
    using LaidWith = std::tuple<std::shared_ptr<const Ui::UiDocument>, std::string, float, float, Fonts, std::uint64_t,
                                std::uint64_t>;
    // What a draw list reads besides: the fonts, the focus, whether it is shown, the element activated by the keys.
    using DrawnWith = std::tuple<Fonts, std::optional<Kernel::EntityId>, bool, std::optional<Kernel::EntityId>>;
    struct Root final {
        // The bindings, compared by value: a component removed leaves no stamp, and an author may write the same values
        // every frame. table is made once for each change; each reader keeps the revision it last read.
        std::vector<std::pair<std::string, Ui::UiBindingValue>> values;
        std::shared_ptr<const Ui::UiBindingTable> table = std::make_shared<const Ui::UiBindingTable>();
        std::uint64_t revision = 1;
        // The revision the lists' rows were last brought to.
        std::uint64_t rowsRevision = 0;
        std::optional<LaidWith> laid;
        // LayoutUi kept the layout this frame.
        bool kept = false;
        DrawnWith drawn;
        // An element was drawn hovered, pressed or edited: what the picture shows, since the element may have gone to
        // another root by now, and an edit's end reaches it a frame late when input and layout share a stage.
        bool drewLive = false;

        void Bind(const Ui::UiBindings& now) {
            if (now.values == values) return;
            values = now.values;
            table = std::make_shared<const Ui::UiBindingTable>(now.Table());
            ++revision;
        }
    };
    std::unordered_map<Kernel::EntityId, Root> roots;
    // An entity of the elements' tree, the changed stamp of the component that puts it there and the write number of its
    // Children (none: it has none).
    using TreeCell = std::tuple<Kernel::EntityId, Kernel::ChangeStamp, std::optional<std::uint64_t>>;
    std::vector<TreeCell> tree;
    std::uint64_t treeRevision = 0;
};

// The author's appearance and pointer defaults are ones to use: until both are, no root is laid out or takes input
// (UI-11).
bool DataUsable(const UiAppearanceState& appearance, const UiPointerDefaultsState& pointer) {
    return appearance.Usable() && pointer.Usable();
}

// UpdateUi's run condition.
bool UiDataUsable(Kernel::Res<UiAppearanceState> appearance, Kernel::Res<UiPointerDefaultsState> pointer) {
    return DataUsable(*appearance, *pointer);
}

// Whether the canvas a root shows moves its focus with the pointer.
bool HoverMovesFocus(const Ui::UiRootState& state, const Ui::UiPointerDefaults& defaults) {
    const Ui::UiCanvas* canvas = Ui::FindCanvas(*state.spawnedDocument, state.spawnedCanvas);
    return canvas != nullptr && Ui::HoverMovesFocus(*canvas, defaults);
}

using PointerRootsQuery = Kernel::Query<Kernel::Read<Ui::UiRoot>, Kernel::Read<Ui::UiRootState>>;

// This frame's picking events put to the roots (UI-14), after PickingHoverSet: each event to the root its target is
// in, on the first interactive element along its target and path (Bevy's propagation up to the button), in the
// root's viewport pixels of the layout the hit was on (the last drawn, before UpdateUi takes this frame's camera); only
// the primary button's presses and clicks, every move. A slider pressed and still held once picking ran is captured
// by its pointer (it hovers the slider alone, so its moves reach it off its box); the release of a slider held the
// frame before is its last move (where the pointer let go). The events are read even while UpdateUi does not run (the
// appearance or the pointer defaults not read): a Message not read waits for its reader, and would be acted on late.
SystemResult CollectUiPointer(Kernel::MessageReader<Picking::PickingMessage> pickingMessages,
                              Kernel::MessageReader<Picking::PointerInput> pointerInputs,
                              Kernel::ResMut<Picking::PickingState> picking, PointerRootsQuery roots,
                              NodesQuery nodes, ParentsQuery parents, BoundsQuery bounds,
                              Kernel::Res<UiAppearanceState> appearanceState,
                              Kernel::Res<UiPointerDefaultsState> pointerState,
                              Kernel::ResMut<UiPointerFrames> framesMut) {
    const std::vector<const Picking::PickingMessage*> messages = pickingMessages.Read();
    const std::vector<const Picking::PointerInput*> inputs = pointerInputs.Read();
    UiPointerFrames& frames = framesMut.Get();
    const std::unordered_set<Kernel::EntityId> heldBefore = std::move(frames.heldSliders);
    frames = UiPointerFrames{};
    if (!DataUsable(*appearanceState, *pointerState)) return {};
    for (const Picking::PointerInput* input : inputs) {
        if (input->action == Picking::PointerInput::Action::Press && input->button == Picking::PointerButton::Primary) {
            frames.none.pressedElsewhere = true;
        }
    }
    const std::unordered_set<Kernel::EntityId> held = HeldElements(nodes, parents, picking.Read());
    const auto put = [&](const Ui::UiPointerEventKind kind, const Picking::PointerEventHead& head,
                         const Picking::HitData& hit, const bool released = false) {
        const std::optional<Kernel::EntityId> element = InteractiveOf(head.target, nodes, parents);
        if (!element) return;
        if (released && !heldBefore.contains(*element)) return;
        const Kernel::EntityId rootId = nodes.Get<Ui::UiNode>(*element)->root;
        const Ui::UiRoot* root = roots.Get<Ui::UiRoot>(rootId);
        const Ui::UiRootState* state = roots.Get<Ui::UiRootState>(rootId);
        const Ui::UiComputedNode* computed = bounds.Get<Ui::UiComputedNode>(*element);
        if (root == nullptr || state == nullptr || state->spawnedDocument == nullptr || !root->acceptsInput ||
            computed == nullptr) {
            return;
        }
        Ui::UiPointerFrame& frame = frames.roots[rootId];
        const bool stillHeld = released || held.contains(*element);
        frame.events.push_back({kind, *element, Ui::ToViewportPixels(*state, head.location.position),
                                computed->boundsPixels, stillHeld});
        if (kind == Ui::UiPointerEventKind::Pressed && stillHeld &&
            nodes.Get<Ui::UiNode>(*element)->element->type == Ui::UiElementType::HorizontalSlider) {
            picking.Get().Capture(head.pointer, *element, hit);
        }
    };
    for (const Picking::PickingMessage* message : messages) {
        std::visit(
            [&](const auto& event) {
                using Event = std::decay_t<decltype(event)>;
                if constexpr (std::is_same_v<Event, Picking::PointerPressed>) {
                    if (event.button == Picking::PointerButton::Primary) put(Ui::UiPointerEventKind::Pressed, event, event.hit);
                } else if constexpr (std::is_same_v<Event, Picking::PointerClicked>) {
                    if (event.button == Picking::PointerButton::Primary) put(Ui::UiPointerEventKind::Clicked, event, event.hit);
                } else if constexpr (std::is_same_v<Event, Picking::PointerMoved>) {
                    put(Ui::UiPointerEventKind::Moved, event, event.hit);
                } else if constexpr (std::is_same_v<Event, Picking::PointerReleased>) {
                    if (event.button == Picking::PointerButton::Primary) {
                        put(Ui::UiPointerEventKind::Moved, event, event.hit, true);
                    }
                } else if constexpr (std::is_same_v<Event, Picking::DragEnded>) {
                    if (event.cancelled) frames.none.dragCancelled = true;
                }
            },
            message->event);
    }
    // A press on an interactive element of a root is not elsewhere for that root.
    for (auto& [root, frame] : frames.roots) {
        const bool pressedHere = std::any_of(frame.events.begin(), frame.events.end(), [](const Ui::UiPointerEvent& e) {
            return e.kind == Ui::UiPointerEventKind::Pressed;
        });
        frame.pressedElsewhere = frames.none.pressedElsewhere && !pressedHere;
        frame.dragCancelled = frames.none.dragCancelled;
    }
    for (const Kernel::EntityId element : held) {
        if (nodes.Get<Ui::UiNode>(element)->element->type == Ui::UiElementType::HorizontalSlider) {
            frames.heldSliders.insert(element);
        }
    }
    return {};
}

// Each root's interaction (Ui::InteractUiNodes) on its element entities, from UiInput and the frame's pointer
// (CollectUiPointer), its edit on the focused field's entity (UiEditing, applied at the stage's end: composition in the
// compose stage reads it), its actions as UiAction.
SystemResult UpdateUi(Kernel::Query<Kernel::Read<Ui::UiRoot>, Kernel::Write<Ui::UiRootState>> roots,
                      Kernel::Query<Kernel::Read<Ui::UiBindings>> bindings, CameraQuery cameras, TargetQuery targets,
                      Kernel::Res<Ui::UiInput> input, Kernel::ResMut<Ui::UiText> text,
                      Kernel::MessageWriter<Ui::UiAction> actions, ChildrenQuery children, NodesQuery nodes,
                      RowsQuery rows, ListItemsQuery listItems, EditingQuery editing, EditCommands edits,
                      Kernel::Res<Ui::UiAppearance> appearance, Kernel::Res<UiPointerFrames> pointers,
                      Kernel::Res<Ui::UiPointerDefaults> pointerDefaults) {
    const Ui::UiNodeQueries queries{children, nodes, rows, listItems};
    roots.ForEach([&](const Kernel::EntityId id, const Ui::UiRoot& root, Kernel::Mut<Ui::UiRootState> stateMut) {
        Ui::UiRootState& state = stateMut.Get();
        // No canvas spawned: the document is not loaded, or it failed (SyncUiNodes told why).
        if (state.spawnedDocument == nullptr) return;
        const std::optional<CameraView> camera = CameraOf(root, cameras, targets);
        if (!camera) {
            state.camera.reset();
            return;
        }
        SetViewport(*camera, state);
        const Ui::UiInput local = root.acceptsInput ? *input : Ui::UiInput{};
        static const Ui::UiPointerFrame kNoPointer;
        const auto found = pointers->roots.find(id);
        const Ui::UiPointerFrame& pointer = !root.acceptsInput           ? kNoPointer
                                            : found != pointers->roots.end() ? found->second
                                                                             : pointers->none;
        const std::optional<Kernel::EntityId> focused = state.focused;
        std::optional<Ui::UiEditing> was;
        if (focused) {
            if (const Ui::UiEditing* edit = editing.Get<Ui::UiEditing>(*focused)) was = *edit;
        }
        // Without input only an edit under way has something to do (it may end): a HUD is not laid out here.
        if (!root.acceptsInput && !was) {
            state.activated.reset();
            return;
        }
        std::optional<Ui::UiEditing> edit = was;
        auto updated = Ui::InteractUiNodes(queries, id, state, BindingsOf(bindings, id), local, pointer, *pointerDefaults,
                                           root.filter,
                                           *appearance, text.Get(), edit);
        // The edit as the interaction left it (a failure keeps what it did before it).
        if (was && (!edit || state.focused != focused)) edits.Remove<Ui::UiEditing>(*focused);
        if (edit && state.focused && (!was || state.focused != focused || !(*edit == *was))) {
            edits.Insert(*state.focused, std::move(*edit));
        }
        if (!updated) {
            state.failure = std::move(updated).error();
            return;
        }
        for (Ui::UiAction& action : updated.value()) actions.Send(std::move(action));
    });
    return {};
}

// The fonts of a root's document that are loaded and not yet in text.
void AddFonts(const Ui::UiRoot& root, const WorldAsset::AssetView& assets, Ui::UiText& text, Ui::UiRootState& state) {
    const auto* handle = std::get_if<Asset::Handle<Ui::UiAsset>>(&root.document);
    if (handle == nullptr) return;
    const Ui::UiAsset* asset = assets.Get(*handle);
    if (asset == nullptr) return;
    for (const auto& [id, reference] : asset->fonts) {
        if (text.HasFont(id)) continue;
        const Text::FontData* font = assets.Get(reference);
        if (font == nullptr) continue;
        auto added = text.AddFont(id, *font);
        if (!added) {
            const Text::TextFailure& failure = added.error();
            state.failure = Ui::UiFailure(Ui::UiFailureCode::FontUnusable, "font '" + id + "' could not be added",
                                          {}, {}, Base::CauseDetail(failure));
        }
    }
}

void RequestTextures(const Ui::UiDrawList& drawList, const WorldAsset::AssetRequests& requests, Ui::UiRootState& state) {
    for (const Ui::UiDrawCommand& command : drawList.commands) {
        const auto* image = std::get_if<Ui::UiImageDraw>(&command);
        if (image == nullptr || image->textureAsset.empty() || state.Texture(image->textureAsset) != nullptr) {
            continue;
        }
        state.textures.emplace_back(image->textureAsset, requests.Load<Image::ImageData>(Asset::AssetId(image->textureAsset)));
    }
}

// The request for the input method in logical pixels of the window (the field and the caret were in physical pixels
// of the viewport).
Input::TextInputRequest RequestFor(const Ui::UiRootState& state) {
    const Ui::UiEditArea& area = *state.editArea;
    const float scale = state.scaleFactor > 0.0F ? state.scaleFactor : 1.0F;
    Input::TextInputRequest request;
    request.enabled = true;
    request.areaPosition = {(state.viewportPosition.x + area.field.x) / scale, (state.viewportPosition.y + area.field.y) / scale};
    request.areaSize = {area.field.width / scale, area.field.height / scale};
    request.cursorOffset = static_cast<std::int32_t>(std::lround(area.caretX / scale));
    return request;
}

using LaidOutQuery = Kernel::Query<Kernel::Read<Ui::UiNode>, Kernel::Read<Ui::UiNodeReads>, Kernel::Read<Ui::UiComputedNode>>;

// What composing reads of the pointer: picking's hover and the elements held (looked for once an element is hovered).
struct PointerLook final {
    const Picking::PickingState& picking;
    NodesQuery& nodes;
    ParentsQuery& parents;
    std::optional<std::unordered_set<Kernel::EntityId>> held;

    bool Holds(const Kernel::EntityId element) {
        if (!held) held = HeldElements(nodes, parents, picking);
        return held->contains(element);
    }
};

// The element entities of root shown in the last layout, in draw order, with the edit of the field being edited and
// the pointer on each (UI-14): hovered unless the canvas's focus follows the pointer (that one shows the focus alone),
// pressed while a pointer that pressed it is still on it (Godot's pressing_inside).
std::vector<Ui::UiLaidOutElement> LaidOut(LaidOutQuery& nodes, EditingQuery& editing, const Ui::UiRootState& state,
                                          PointerLook& pointer, const bool hoverMovesFocus) {
    std::vector<Ui::UiLaidOutElement> elements;
    elements.reserve(state.stack.size());
    for (const Kernel::EntityId id : state.stack) {
        const auto* node = nodes.Get<Ui::UiNode>(id);
        const auto* reads = nodes.Get<Ui::UiNodeReads>(id);
        const auto* computed = nodes.Get<Ui::UiComputedNode>(id);
        if (node == nullptr || reads == nullptr || computed == nullptr) continue;
        const bool hovered = pointer.picking.IsHovered(id);
        elements.push_back({node->element.get(), computed->boundsPixels, computed->clipPixels, reads, id,
                            editing.Get<Ui::UiEditing>(id), hovered && !hoverMovesFocus,
                            hovered && pointer.Holds(id), computed->radiusPixels});
    }
    return elements;
}

SystemResult ComposeUi(Kernel::Query<Kernel::Write<Ui::UiRootState>> roots, LaidOutQuery nodes, EditingQuery editing,
                       Kernel::Res<WorldAsset::AssetRequests> requests, Kernel::ResMut<Ui::UiText> textMut,
                       Kernel::Local<UiRequestState> requestState,
                       Kernel::ResMut<Input::TextInputRequest> textInputRequest,
                       Kernel::Res<Ui::UiAppearance> appearance, Kernel::Res<Picking::PickingState> picking,
                       NodesQuery elementNodes, ParentsQuery parents,
                       Kernel::Res<Ui::UiPointerDefaults> pointerDefaults, Kernel::ResMut<UiReuse> reuseMut,
                       Kernel::Query<Kernel::Changed<Ui::UiNode>> rewritten) {
    Ui::UiText& text = textMut.Get();
    UiReuse& reuse = reuseMut.Get();
    std::optional<Input::TextInputRequest> wish;
    PointerLook pointer{*picking, elementNodes, parents, std::nullopt};
    const bool newLook = appearance.Changed();
    roots.ForEach([&](const Kernel::EntityId id, Kernel::Mut<Ui::UiRootState> stateMut) {
        Ui::UiRootState& state = stateMut.Get();
        UiReuse::Root& last = reuse.roots[id];
        // The fonts again: a root after this one may have brought one since LayoutUi took this root's. An edit is looked
        // for on every element: with input in this stage the focus has moved on while the edit it ended is still there.
        // So is an element an author took away or wrote (since this System last ran) after LayoutUi's look at the tree.
        const UiReuse::DrawnWith now{UiReuse::Fonts{text.Id(), text.FontRevision()}, state.focused, state.focusVisible,
                                     state.activated};
        if (last.kept && state.shown && !state.failure && !newLook && last.drawn == now && !last.drewLive &&
            !picking->IsHovered(id) && std::all_of(state.stack.begin(), state.stack.end(), [&](const Kernel::EntityId node) {
                return nodes.Contains(node) && !rewritten.Contains(node) && !editing.Contains(node);
            })) {
            return;
        }
        // The skipped elements are the layout's (LayoutUi, this frame).
        state.shown = false;
        state.drawList.commands.clear();
        state.editArea.reset();
        // No canvas spawned, or LayoutUi drew the root on no camera this frame (none found, or the author's appearance
        // not read yet).
        if (state.spawnedDocument == nullptr || !state.camera) return;
        const std::vector<Ui::UiLaidOutElement> elements =
            LaidOut(nodes, editing, state, pointer, HoverMovesFocus(state, *pointerDefaults));
        last.drawn = now;
        last.drewLive = std::any_of(elements.begin(), elements.end(), [](const Ui::UiLaidOutElement& element) {
            return element.hovered || element.pressed || element.editing != nullptr;
        });
        auto composed = Ui::ComposeUiNodes(state, elements, *appearance, text);
        if (!composed) {
            state.failure = std::move(composed).error();
            return;
        }
        Ui::UiFrame frame = std::move(composed).value();
        state.drawList = std::move(frame.drawList);
        state.editArea = frame.editArea;
        RequestTextures(state.drawList, *requests, state);
        if (state.editArea && !wish) wish = RequestFor(state);
        // What ui_render draws: a draw list with no failure this frame.
        state.shown = !state.failure;
    });
    text.EndFrame();

    // Written only when world_ui's own wish changes (IN-4: another writer, ImGui, is not overwritten every frame).
    UiRequestState& written = *requestState;
    const Input::TextInputRequest next = wish.value_or(Input::TextInputRequest{});
    if (!written.written ? next.enabled : !(*written.written == next)) {
        textInputRequest.Get() = next;
        written.written = next;
    }
    return {};
}

// ---- LayoutUi: where each element is, into its UiComputedNode (one layout: Ui::LayoutUiNodes, the same-frame
// query, UI-10)

[[nodiscard]] bool SameRect(const Math::Rect a, const Math::Rect b) noexcept {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

[[nodiscard]] bool SameComputed(const Ui::UiComputedNode& a, const Ui::UiComputedNode& b) noexcept {
    return a.shown == b.shown && a.drawOrder == b.drawOrder && SameRect(a.boundsPixels, b.boundsPixels) &&
           SameRect(a.clipPixels, b.clipPixels) && a.radiusPixels == b.radiusPixels;
}

SystemResult LayoutUi(Kernel::Query<Kernel::Read<Ui::UiRoot>, Kernel::Write<Ui::UiRootState>> roots,
                           Kernel::Query<Kernel::Read<Ui::UiBindings>> bindings, CameraQuery cameras,
                           TargetQuery targets, Kernel::Res<WorldAsset::AssetView> assets,
                           Kernel::ResMut<Ui::UiText> text, ChildrenQuery children, NodesQuery nodes, RowsQuery rows,
                           ListItemsQuery listItems, Kernel::Query<Kernel::Write<Ui::UiComputedNode>> computed,
                           Kernel::Query<Kernel::Write<Ui::UiNodeReads>> nodeReads,
                           Kernel::Res<UiAppearanceState> appearanceState,
                           Kernel::Res<UiPointerDefaultsState> pointerState, Kernel::ResMut<UiReuse> reuseMut) {
    const Ui::UiNodeQueries queries{children, nodes, rows, listItems};
    UiReuse& reuse = reuseMut.Get();
    for (auto& [id, last] : reuse.roots) last.kept = false;
    // None: laid out before and kept.
    std::unordered_map<Kernel::EntityId, std::optional<Ui::UiComputedNode>> laidOut;
    std::vector<Ui::UiNodeReads> reads;
    roots.ForEach([&](const Kernel::EntityId id, const Ui::UiRoot& root, Kernel::Mut<Ui::UiRootState> stateMut) {
        Ui::UiRootState& state = stateMut.Get();
        UiReuse::Root& last = reuse.roots[id];
        // The author's appearance or pointer defaults not read yet: nothing is laid out and the root is drawn on no
        // camera (UI-11).
        const std::optional<CameraView> camera =
            DataUsable(*appearanceState, *pointerState) ? CameraOf(root, cameras, targets) : std::nullopt;
        if (camera) {
            SetViewport(*camera, state);
        } else {
            state.camera.reset();
        }
        std::optional<UiReuse::LaidWith> with;
        if (camera && state.spawnedDocument != nullptr) {
            // The fonts first: one that arrived this frame is what the texts are measured with.
            AddFonts(root, *assets, text.Get(), state);
            const Ui::UiBindings* bound = bindings.Get<Ui::UiBindings>(id);
            last.Bind(bound != nullptr ? *bound : Ui::UiBindings{});
            with.emplace(state.spawnedDocument, state.spawnedCanvas, state.viewport.width, state.viewport.height,
                         UiReuse::Fonts{text.Read().Id(), text.Read().FontRevision()}, last.revision, reuse.treeRevision);
            if (state.shown && !state.failure && last.laid == with) {
                last.kept = true;
                // The elements it laid out, not those whose UiNode names it: an author may have moved one here.
                for (const Kernel::EntityId node : state.stack) laidOut[node] = std::nullopt;
                return;
            }
        }
        last.laid.reset();
        state.skipped.clear();
        state.stack.clear();
        if (!with) return;
        reads.clear();
        auto layout = Ui::LayoutUiNodes(queries, id, *state.spawnedDocument, *last.table, state.viewport, text.Get(),
                                        &reads);
        if (!layout) {
            state.failure = std::move(layout).error();
            return;
        }
        const std::vector<Ui::UiEvaluatedElement>& elements = layout.value().elements;
        state.stack.reserve(elements.size());
        for (std::size_t i = 0; i < elements.size(); ++i) {
            const Ui::UiEvaluatedElement& element = elements[i];
            laidOut[element.node] = Ui::UiComputedNode{element.boundsPixels, element.clipPixels, element.drawOrder, true,
                                                       element.radiusPixels};
            state.stack.push_back(element.node);
            // Written only when it changes, so Changed<UiNodeReads> tells a change. An element left out keeps the
            // reads it last drew with (it is not drawn).
            if (const Ui::UiNodeReads* now = nodeReads.Get<Ui::UiNodeReads>(element.node); now != nullptr && !(*now == reads[i])) {
                nodeReads.GetMut<Ui::UiNodeReads>(element.node).Get() = std::move(reads[i]);
            }
        }
        state.skipped = std::move(layout.value().skipped);
        last.laid = std::move(with);
    });
    computed.ForEach([&](const Kernel::EntityId id, Kernel::Mut<Ui::UiComputedNode> cell) {
        const auto found = laidOut.find(id);
        if (found != laidOut.end() && !found->second) return;
        const Ui::UiComputedNode next = found != laidOut.end() ? *found->second : Ui::UiComputedNode{};
        if (!SameComputed(cell.Read(), next)) cell.Get() = next;
    });
    return {};
}

// ---- SyncUiNodes: the element entities (UiNode.hpp; declaration v8-arch-gyo2-ui-node-entities, sections 3.2 to 3.5)

using Exclusive = Kernel::ExclusiveWorld<>;
using EntityList = std::vector<Kernel::EntityId>;
using NodeTable = std::vector<std::pair<std::string, Kernel::EntityId>>;

// The children of an entity, in order; none when it has none.
Base::Result<EntityList, Kernel::KernelError> ChildrenOf(Exclusive& world, const Kernel::EntityId id) {
    auto read = world.Read<Kernel::Children>(id, [](const Kernel::Children& children) {
        return EntityList(children.begin(), children.end());
    });
    if (!read) return Base::Err(std::move(read).error());
    return std::move(read).value().value_or(EntityList{});
}

// The rows a list shows: its binding's items, at most max_items. None when the binding does not resolve: the list is
// left out of the frame and its rows stay as they are.
std::optional<std::size_t> RowCount(const Ui::UiElement& list, const Ui::UiDocument& document,
                                    const Ui::UiBindingTable& bindings) {
    auto reads = Ui::ResolveUiNodeReads(list, nullptr, document, bindings);
    if (!reads || !reads.value().value) return std::nullopt;
    const auto* items = std::get_if<Ui::UiList>(&*reads.value().value);
    if (items == nullptr) return std::nullopt;
    return std::min(list.maxItems, items->items.size());
}

// Spawns the elements of one root, now: each spawn is applied before the next, so a parent is alive before its
// children name it and Children follows the spawn order, which is document order (the kernel's Children keeps the
// attach order and is not reordered, kernel RC 27).
// Picking's Pickable of an element that wrote "pickable": false, and of what is under it: neither hovered nor blocking
// (Bevy's Pickable::IGNORE).
constexpr Picking::Pickable kIgnoredByPointer{.blocksLower = false, .hoverable = false};

struct Spawner final {
    Exclusive& world;
    Kernel::EntityId root;
    const Ui::UiDocument& document;
    const Ui::UiBindingTable& bindings;

    // element and what is below it under parent; its id into nodes unless null (a list's rows). pickableAbove: false
    // when an element above it wrote "pickable": false; such an element, and one that writes it, is kept out of the
    // pointer's hits (kIgnoredByPointer).
    SystemResult Element(const Kernel::EntityId parent, const Ui::UiElement& element,
                         const std::optional<std::size_t> row, NodeTable* nodes, const bool pickableAbove) {
        const bool pickable = pickableAbove && element.pickable.value_or(true);
        Ui::UiNode node{root, Ui::NodeElementOf(element), row};
        auto spawned = pickable ? world.Spawn(std::move(node), Ui::UiNodeReads{}, Ui::UiComputedNode{},
                                              Kernel::ChildOf{parent})
                                : world.Spawn(std::move(node), Ui::UiNodeReads{}, Ui::UiComputedNode{},
                                              Kernel::ChildOf{parent}, kIgnoredByPointer);
        if (!spawned) return Base::Err(std::move(spawned).error());
        const Kernel::EntityId id = *spawned;
        if (nodes != nullptr) nodes->emplace_back(element.id, id);
        if (element.type == Ui::UiElementType::FixedStepList) {
            // The rows' container first, so the rows come before the list's own children.
            auto container = world.Spawn(Ui::UiListItems{.pickable = pickable}, Kernel::ChildOf{id});
            if (!container) return Base::Err(std::move(container).error());
            if (const std::optional<std::size_t> count = RowCount(element, document, bindings)) {
                if (auto grown = Rows(*container, element, 0, *count, pickable); !grown) return grown;
            }
        }
        for (const Ui::UiElement& child : element.children) {
            if (auto done = Element(id, child, row, nodes, pickable); !done) return done;
        }
        return {};
    }

    // Rows [from, to) of list at the tail of its container; pickable as its container's (UiListItems).
    SystemResult Rows(const Kernel::EntityId container, const Ui::UiElement& list, const std::size_t from,
                      const std::size_t to, const bool pickable) {
        for (std::size_t index = from; index < to; ++index) {
            auto row = world.Spawn(Ui::UiListRow{index}, Kernel::ChildOf{container});
            if (!row) return Base::Err(std::move(row).error());
            for (const Ui::UiElement& item : list.itemTemplate) {
                if (auto done = Element(*row, item, index, nullptr, pickable); !done) return done;
            }
        }
        return {};
    }
};

// Despawns the root's element entities (their subtrees go with them); the root's other children stay.
SystemResult DespawnElements(Exclusive& world, const Kernel::EntityId root) {
    auto children = ChildrenOf(world, root);
    if (!children) return Base::Err(std::move(children).error());
    for (const Kernel::EntityId child : children.value()) {
        auto owner = world.Read<Ui::UiNode>(child, [](const Ui::UiNode& node) { return node.root; });
        if (!owner) return Base::Err(std::move(owner).error());
        if (owner.value() != root) continue;
        if (auto gone = world.Despawn(child); !gone) return Base::Err(std::move(gone).error());
    }
    return {};
}

// A list's rows brought to its binding's length: added or despawned at the tail only, so row i stays the same entity.
// element is the list's own (its UiNode's), which keeps the template.
SystemResult SyncRows(Spawner& spawner, const Kernel::EntityId list, const Ui::UiElement& element) {
    const std::optional<std::size_t> count = RowCount(element, spawner.document, spawner.bindings);
    if (!count) return {};
    auto children = ChildrenOf(spawner.world, list);
    if (!children) return Base::Err(std::move(children).error());
    if (children.value().empty()) return {};
    // The rows' container is the list's first child (Spawner::Element spawns it first).
    const Kernel::EntityId container = children.value().front();
    auto items = spawner.world.Read<Ui::UiListItems>(container, [](const Ui::UiListItems& found) { return found; });
    if (!items) return Base::Err(std::move(items).error());
    if (!items.value()) return {};
    auto rows = ChildrenOf(spawner.world, container);
    if (!rows) return Base::Err(std::move(rows).error());
    const std::size_t have = rows.value().size();
    if (*count > have) return spawner.Rows(container, element, have, *count, items.value()->pickable);
    for (std::size_t index = *count; index < have; ++index) {
        if (auto gone = spawner.world.Despawn(rows.value()[index]); !gone) return Base::Err(std::move(gone).error());
    }
    return {};
}

// The entity of id in a root's table; none when it has none.
std::optional<Kernel::EntityId> Lookup(const NodeTable& nodes, const std::string_view id) {
    for (const auto& entry : nodes) {
        if (entry.first == id) return entry.second;
    }
    return std::nullopt;
}

// Where the focus goes on a canvas spawned anew: its default_focus, else the first of its focus_order, else nowhere.
std::optional<Kernel::EntityId> DefaultFocus(const Ui::UiCanvas& canvas, const NodeTable& nodes) {
    if (canvas.defaultFocus) return Lookup(nodes, *canvas.defaultFocus);
    if (!canvas.focusOrder.empty()) return Lookup(nodes, canvas.focusOrder.front());
    return std::nullopt;
}

// What a root's interaction knew of the elements it spawned before: the focused element's id and its edit.
struct Carried final {
    std::optional<std::string> focused;
    std::optional<Ui::UiEditing> edit;
};

Base::Result<Carried, Kernel::KernelError> CarriedFrom(Exclusive& world, const std::optional<Kernel::EntityId> focused) {
    Carried carried;
    if (!focused) return carried;
    auto id = world.Read<Ui::UiNode>(*focused, [](const Ui::UiNode& node) { return node.element->id; });
    if (!id) return Base::Err(std::move(id).error());
    carried.focused = std::move(id).value();
    auto edit = world.Read<Ui::UiEditing>(*focused, [](const Ui::UiEditing& editing) { return editing; });
    if (!edit) return Base::Err(std::move(edit).error());
    carried.edit = std::move(edit).value();
    return carried;
}

// The elements' tree as it is (UiReuse::tree). What is written after this call takes a later stamp, but this System's own
// changes; an element moved changes the Children it left and those it joined.
std::vector<UiReuse::TreeCell> TreeOf(Exclusive& world) {
    std::vector<UiReuse::TreeCell> tree;
    // A root is only there: an author may write it every frame, and what a layout reads of it is compared by value.
    world.ReadColumn<Ui::UiRoot>([&tree](const Kernel::EntityId id, Kernel::ChangeStamp, Kernel::ChangeStamp,
                                         const Ui::UiRoot&) { tree.push_back({id, 0, {}}); });
    const auto add = [&tree](const Kernel::EntityId id, Kernel::ChangeStamp, const Kernel::ChangeStamp changed,
                             const auto&) { tree.push_back({id, changed, {}}); };
    world.ReadColumn<Ui::UiNode>(add);
    world.ReadColumn<Ui::UiListItems>(add);
    world.ReadColumn<Ui::UiListRow>(add);
    for (auto& [id, changed, childrenWrite] : tree) childrenWrite = world.LastWrite<Kernel::Children>(id);
    return tree;
}

// root's bindings, and whether they changed since its lists' rows were last brought to them (the caller does it now).
// Neither call here fails: they tell whether the value is there, and UiReuse always is (Prepare puts it in).
auto BindRoot(Exclusive& world, const Kernel::EntityId root) {
    return world.Modify<UiReuse>([&](UiReuse& reuse) {
        UiReuse::Root& last = reuse.roots[root];
        const auto read = world.Read<Ui::UiBindings>(root, [&last](const Ui::UiBindings& now) { last.Bind(now); });
        if (!read.value()) last.Bind({});
        return std::pair(last.table, std::exchange(last.rowsRevision, last.revision) != last.revision);
    });
}

// SyncUiNodes (two Systems, one mount each: SyncUiNodes before UpdateUi, SyncUiNodesForLayout before LayoutUi,
// so the rows a list's binding asks for in Update are there when the frame is laid out): each root's elements spawned
// for its document and canvas, spawned again whole when either changes (the document reloaded included; Bevy's
// world_asset_spawner despawns and spawns again, bevy_world_serialization/src/world_asset_spawner.rs:365-372),
// despawned when the document is not loaded or the entity is no longer a root; each list's rows brought to its
// binding. A canvas spawned anew takes its default focus; the document reloaded on the same canvas takes the focus and
// the edit back by the elements' ids (UI-9; the edit only while its binding is as it began, UI-4). A document that
// does not validate, or a canvas it does not have, spawns nothing and is the root's failure (UI-3), tried again each
// frame. Its changes are made now (ExclusiveWorld): a stage has no sync point of its own before its end, and the
// Systems after it in the stage read the entities. frameStart: the first of the frame, which clears the roots'
// failures of the last frame; the other one records the tree LayoutUi reads: an author's change to it between the two
// is laid out in the next frame (as Bevy's, bevy_ui/src/lib.rs:193-202).
SystemResult SyncNodes(Exclusive& world, const bool frameStart) {
    struct RootRef final {
        Kernel::EntityId id{};
        Ui::UiDocumentRef document;
        std::string canvas;
    };
    std::vector<RootRef> roots;
    world.ReadColumn<Ui::UiRoot>([&roots](const Kernel::EntityId id, Kernel::ChangeStamp, Kernel::ChangeStamp,
                                          const Ui::UiRoot& root) { roots.push_back({id, root.document, root.canvas}); });
    struct NodeRef final {
        Kernel::EntityId id{};
        Kernel::EntityId root{};
        std::shared_ptr<const Ui::UiElement> list;  // the element when it is a fixed-step list
    };
    std::vector<NodeRef> nodes;
    world.ReadColumn<Ui::UiNode>([&nodes](const Kernel::EntityId id, Kernel::ChangeStamp, Kernel::ChangeStamp,
                                          const Ui::UiNode& node) {
        const bool list = node.element->type == Ui::UiElementType::FixedStepList;
        nodes.push_back({id, node.root, list ? node.element : nullptr});
    });

    // The elements of an entity that is no longer a root (its UiRoot removed); a despawned root takes its own.
    const auto isRoot = [&roots](const Kernel::EntityId id) {
        return std::any_of(roots.begin(), roots.end(), [id](const RootRef& root) { return root.id == id; });
    };
    std::vector<UiReuse::TreeCell> tree = TreeOf(world);
    auto changed = world.Modify<UiReuse>([&](UiReuse& reuse) {
        // What is kept of an entity that is no longer a root holds its document: it goes.
        std::erase_if(reuse.roots, [&isRoot](const auto& last) { return !isRoot(last.first); });
        return reuse.tree != tree;
    });
    if (!changed) return Base::Err(std::move(changed).error());
    // Not the tree last laid out: every list's rows are looked at.
    const bool treeChanged = changed.value().value_or(true);
    const Kernel::ChangeStamp untouched = world.Stamp();
    for (const NodeRef& node : nodes) {
        if (isRoot(node.root)) continue;
        if (auto gone = world.Despawn(node.id); !gone) return Base::Err(std::move(gone).error());
    }
    // Its state no longer tells of elements spawned, so it spawns them again once it is a root again.
    std::vector<Kernel::EntityId> unrooted;
    world.ReadColumn<Ui::UiRootState>([&](const Kernel::EntityId id, Kernel::ChangeStamp, Kernel::ChangeStamp,
                                          const Ui::UiRootState& state) {
        if (!isRoot(id) && (state.spawnedDocument != nullptr || !state.nodes.empty())) unrooted.push_back(id);
    });
    for (const Kernel::EntityId id : unrooted) {
        auto reset = world.Modify<Ui::UiRootState>(id, [](Ui::UiRootState& state) {
            state.spawnedDocument.reset();
            state.spawnedCanvas.clear();
            state.nodes.clear();
            state.focused.reset();
            state.focusVisible = true;
            state.activated.reset();
        });
        if (!reset) return Base::Err(std::move(reset).error());
    }

    for (const RootRef& root : roots) {
        struct Spawned final {
            std::shared_ptr<const Ui::UiDocument> document;
            std::string canvas;
            std::optional<Kernel::EntityId> focused;
            bool failed = false;
        };
        auto spawned = world.Read<Ui::UiRootState>(root.id, [](const Ui::UiRootState& state) {
            return Spawned{state.spawnedDocument, state.spawnedCanvas, state.focused, state.failure.has_value()};
        });
        if (!spawned) return Base::Err(std::move(spawned).error());
        if (!spawned.value()) continue;
        if (frameStart && spawned.value()->failed) {
            auto cleared = world.Modify<Ui::UiRootState>(root.id, [](Ui::UiRootState& state) { state.failure.reset(); });
            if (!cleared) return Base::Err(std::move(cleared).error());
        }
        auto shown = world.Read<WorldAsset::AssetView>([&root](const WorldAsset::AssetView& assets) {
            return DocumentOf(root.document, assets);
        });
        if (!shown) return Base::Err(std::move(shown).error());
        const std::shared_ptr<const Ui::UiDocument> document = shown.value().value_or(nullptr);
        auto bound = BindRoot(world, root.id);
        if (!bound) return Base::Err(std::move(bound).error());
        const auto& [table, rowsDue] = *bound.value();
        const Ui::UiBindingTable& bindings = *table;

        const Spawned& before = *spawned.value();
        if (document != nullptr && document == before.document && root.canvas == before.canvas) {
            if (!treeChanged && !rowsDue) continue;
            Spawner spawner{world, root.id, *document, bindings};
            for (const NodeRef& node : nodes) {
                if (node.root != root.id || node.list == nullptr) continue;
                if (auto synced = SyncRows(spawner, node.id, *node.list); !synced) return synced;
            }
            continue;
        }
        // Nothing spawned and nothing to spawn.
        if (document == nullptr && before.document == nullptr) continue;

        // The document reloaded on the same canvas keeps what the interaction knew, by the elements' ids.
        const bool reload = document != nullptr && before.document != nullptr && root.canvas == before.canvas;
        Carried carried;
        if (reload) {
            auto from = CarriedFrom(world, before.focused);
            if (!from) return Base::Err(std::move(from).error());
            carried = std::move(from).value();
        }
        if (auto gone = DespawnElements(world, root.id); !gone) return gone;

        NodeTable spawnedNodes;
        const Ui::UiCanvas* canvas = nullptr;
        std::optional<Ui::UiFailure> failure;
        if (document != nullptr) {
            if (auto validated = Ui::UiDocumentCodec::Validate(*document); !validated) {
                failure = std::move(validated).error();
            } else if (canvas = Ui::FindCanvas(*document, root.canvas); canvas == nullptr) {
                failure = Ui::UiFailure(Ui::UiFailureCode::MissingReference, "unknown canvas '" + root.canvas + "'");
            }
        }
        std::optional<Kernel::EntityId> focus;
        if (canvas != nullptr) {
            Spawner spawner{world, root.id, *document, bindings};
            for (const Ui::UiElement& element : canvas->children) {
                if (auto done = spawner.Element(root.id, element, std::nullopt, &spawnedNodes, true); !done) return done;
            }
            if (carried.focused) focus = Lookup(spawnedNodes, *carried.focused);
            if (!focus) focus = DefaultFocus(*canvas, spawnedNodes);
            // The edit goes on with its field when the field is still a text field whose binding is as it began.
            if (carried.edit && focus && focus == Lookup(spawnedNodes, *carried.focused)) {
                auto element = world.Read<Ui::UiNode>(*focus, [](const Ui::UiNode& node) { return node.element; });
                if (!element) return Base::Err(std::move(element).error());
                const std::shared_ptr<const Ui::UiElement> field = element.value().value_or(nullptr);
                if (field != nullptr && field->type == Ui::UiElementType::TextField) {
                    auto reads = Ui::ResolveUiNodeReads(*field, nullptr, *document, bindings);
                    const auto* value = reads && reads.value().value ? std::get_if<std::string>(&*reads.value().value) : nullptr;
                    if (value != nullptr && *value == carried.edit->startValue) {
                        if (auto put = world.Insert(*focus, std::move(*carried.edit)); !put) {
                            return Base::Err(std::move(put).error());
                        }
                    }
                }
            }
        }
        auto recorded = world.Modify<Ui::UiRootState>(root.id, [&](Ui::UiRootState& state) {
            state.spawnedDocument = canvas != nullptr ? document : nullptr;
            state.spawnedCanvas = canvas != nullptr ? root.canvas : std::string();
            state.nodes = std::move(spawnedNodes);
            state.focused = focus;
            // A canvas shown anew shows its focus (a menu called up by the keys shows where it is).
            state.focusVisible = true;
            state.activated.reset();
            if (failure) state.failure = std::move(failure);
        });
        if (!recorded) return Base::Err(std::move(recorded).error());
    }
    if (frameStart) return {};
    // Looked at again after a change of this sync's own (each takes a new stamp), so it is laid out this frame.
    if (world.Stamp() != untouched) tree = TreeOf(world);
    auto recorded = world.Modify<UiReuse>([&tree](UiReuse& reuse) {
        if (reuse.tree == tree) return;
        reuse.tree = std::move(tree);
        ++reuse.treeRevision;
    });
    if (!recorded) return Base::Err(std::move(recorded).error());
    return {};
}

SystemResult SyncUiNodes(Exclusive world) { return SyncNodes(world, true); }
SystemResult SyncUiNodesForLayout(Exclusive world) { return SyncNodes(world, false); }

Kernel::SystemOptions InSet(std::string name, const std::string& schedule, const std::string& stage,
                            std::vector<Kernel::OrderTarget> after) {
    Kernel::SystemOptions system;
    system.name = std::move(name);
    Kernel::Mount mount;
    mount.schedule = schedule;
    mount.stage = stage;
    mount.sets.push_back(UiSet{});
    mount.after = std::move(after);
    system.mounts.push_back(std::move(mount));
    return system;
}


// ---- PickUiNodes: the UI backend of picking (Bevy's ui_picking, bevy_ui/src/picking_backend.rs)

// A root the pointers may be on this frame: it takes input and was drawn, on a camera that is still there.
struct RootCandidate final {
    Kernel::EntityId entity{};
    const Ui::UiRootState* state = nullptr;
    std::int32_t order = 0;
    Kernel::EntityId camera{};
    std::int32_t cameraOrder = 0;
    Camera::CameraTarget target{};
};

// Roots of one camera and one order: one sorting group of picking, its roots in draw order reversed.
struct RootGroup final {
    std::span<const RootCandidate> roots;
    Picking::PickOrder order;
    Camera::CameraTarget target{};
};

using PickRootsQuery = Kernel::Query<Kernel::Read<Ui::UiRoot>, Kernel::Read<Ui::UiRootState>>;
using PickCamerasQuery = Kernel::Query<Kernel::Read<Camera::Camera>>;
using ComputedQuery = Kernel::Query<Kernel::Read<Ui::UiComputedNode>>;

// The roots drawn over a camera's world are one layer above it (PickOrder::layer).
constexpr std::int32_t kUiLayer = 1;

// The roots in draw order reversed: by camera, then the one drawn on top first ((order, entity) larger, as ui_render
// draws them).
std::vector<RootCandidate> RootCandidates(PickRootsQuery& roots, PickCamerasQuery& cameras, TargetQuery& targets) {
    std::vector<RootCandidate> candidates;
    roots.ForEach([&](const Kernel::EntityId id, const Ui::UiRoot& root, const Ui::UiRootState& state) {
        if (!root.acceptsInput || !state.shown || !state.camera) return;
        const Camera::Camera* camera = cameras.Get<Camera::Camera>(*state.camera);
        if (camera == nullptr) return;
        const Camera::CameraTarget* target = targets.Get<Camera::CameraTarget>(*state.camera);
        candidates.push_back({id, &state, root.order, *state.camera, camera->order,
                              target != nullptr ? *target : Camera::kMainTarget});
    });
    std::sort(candidates.begin(), candidates.end(), [](const RootCandidate& a, const RootCandidate& b) {
        if (a.camera != b.camera) return a.camera < b.camera;
        if (a.order != b.order) return a.order > b.order;
        return a.entity > b.entity;
    });
    return candidates;
}

// The candidates (sorted) cut into their groups.
std::vector<RootGroup> GroupsOf(const std::vector<RootCandidate>& candidates) {
    std::vector<RootGroup> groups;
    for (std::size_t first = 0; first < candidates.size();) {
        std::size_t end = first + 1;
        while (end < candidates.size() && candidates[end].camera == candidates[first].camera &&
               candidates[end].order == candidates[first].order) {
            ++end;
        }
        const RootCandidate& head = candidates[first];
        groups.push_back({std::span(candidates).subspan(first, end - first),
                          Picking::PickOrder{head.cameraOrder, kUiLayer, head.order}, head.target});
        first = end;
    }
    return groups;
}

// The elements of root under the pointer at position (logical pixels of the root's camera's target), the one on top
// first, each with the next depth: those of the last layout (the frame the player saw) whose bounds and clip hold the
// point. A clip is in the design canvas, which no scale mode lets out of the viewport: a point outside the viewport is
// in none.
void PickRoot(const RootCandidate& root, const Math::Vec2 position, ComputedQuery& computed, float& depth,
              std::vector<std::pair<Kernel::EntityId, Picking::HitData>>& picks) {
    const Ui::UiRootState& state = *root.state;
    const Math::Vec2 point = Ui::ToViewportPixels(state, position);
    for (auto it = state.stack.rbegin(); it != state.stack.rend(); ++it) {
        const Ui::UiComputedNode* node = computed.Get<Ui::UiComputedNode>(*it);
        if (node == nullptr) continue;  // despawned since the layout
        const Math::Rect bounds = node->boundsPixels;
        if (!Ui::ContainsUiPoint(bounds, node->radiusPixels, point) || !Ui::ContainsUiPoint(node->clipPixels, point)) continue;
        Picking::HitData hit;
        hit.camera = root.camera;
        hit.depth = depth;
        // Relative to the element: (-0.5, -0.5) its top-left, (0.5, 0.5) its bottom-right (Bevy's).
        hit.position = Math::Vec3{(point.x - bounds.x) / bounds.width - 0.5F, (point.y - bounds.y) / bounds.height - 0.5F,
                                  0.0F};
        picks.emplace_back(*it, hit);
        depth += 1.0F;
    }
}

// Each pointer's hits on the roots: one PointerHits per group, the roots of one order in it in draw order (PickOrder
// cannot tell them apart, the depth does).
SystemResult PickUiNodes(Kernel::Res<WorldPicking::PointerLocations> pointers, PickRootsQuery roots,
                         PickCamerasQuery cameras, TargetQuery targets, ComputedQuery computed,
                         Kernel::MessageWriter<Picking::PointerHits> hits) {
    if (pointers->All().empty()) return {};
    const std::vector<RootCandidate> candidates = RootCandidates(roots, cameras, targets);
    const std::vector<RootGroup> groups = GroupsOf(candidates);
    for (const auto& [pointer, location] : pointers->All()) {
        for (const RootGroup& group : groups) {
            if (group.target != location.target) continue;
            std::vector<std::pair<Kernel::EntityId, Picking::HitData>> picks;
            float depth = 0.0F;
            for (const RootCandidate& root : group.roots) PickRoot(root, location.position, computed, depth, picks);
            if (!picks.empty()) hits.Send(Picking::PointerHits{pointer, group.order, std::move(picks)});
        }
    }
    return {};
}

template <class T>
void PutIfAbsent(Kernel::World& world, T value) {
    if (world.Resource<T>() == nullptr) world.SetResource(std::move(value));
}

} // namespace

void WorldUiModule::Build(Orchestration::WorldSetup& setup) {
    const UiOptions& options = OptionsOf(setup.Options<UiOptions>());
    Kernel::Registrar& r = setup.Registrar();
    r.Component<Ui::UiRoot>({.name = "UiRoot"});
    r.Component<Ui::UiBindings>({.name = "UiBindings"});
    r.Component<Ui::UiRootState>({.name = "UiRootState"});
    r.InitialValue<Ui::UiRootState, &StateFromRoot>();
    r.Component<Ui::UiNode>({.name = "UiNode"});
    r.Component<Ui::UiNodeReads>({.name = "UiNodeReads"});
    r.Component<Ui::UiListItems>({.name = "UiListItems"});
    r.Component<Ui::UiListRow>({.name = "UiListRow"});
    r.Component<Ui::UiComputedNode>({.name = "UiComputedNode"});
    r.Component<Ui::UiEditing>({.name = "UiEditing"});
    r.Message<Ui::UiAction>({.name = "UiAction"});
    r.Resource<Ui::UiInput>({.name = "UiInput"});
    r.Resource<Ui::UiText>({.name = "UiText"});
    r.Set({.name = std::string(UiSet::kName), .schedule = options.inputSchedule});
    if (options.composeSchedule != options.inputSchedule) {
        r.Set({.name = std::string(UiSet::kName), .schedule = options.composeSchedule});
    }
    // The engine's appearance: its own file, which writes every field.
    auto parsed = Ui::ParseUiAppearance(Detail::EngineAppearanceText(), "world_ui/data/ui_appearance.defaults.json");
    GYO_ASSERT(parsed.has_value() && "world_ui's own appearance file is a valid gyo.ui_appearance file");
    auto engine = Ui::CompleteUiAppearance(*parsed);
    GYO_ASSERT(engine.has_value() && "world_ui's own appearance file writes every field");
    // The engine's pointer defaults: its own file, which writes every field.
    auto pointerParsed =
        Ui::ParseUiPointerDefaults(Detail::EnginePointerDefaultsText(), "world_ui/data/ui_pointer.defaults.json");
    GYO_ASSERT(pointerParsed.has_value() && "world_ui's own pointer file is a valid gyo.ui_pointer file");
    auto enginePointer = Ui::CompleteUiPointerDefaults(*pointerParsed);
    GYO_ASSERT(enginePointer.has_value() && "world_ui's own pointer file writes every field");
    std::vector<Kernel::OrderTarget> afterInput{Input::InputSet{}};
    if (options.defaultInputMapping) {
        r.AddSystem<&MapUiInput>(InSet(std::string(MapUiInputSystem::kName), options.inputSchedule, options.inputStage, afterInput));
        afterInput.push_back(MapUiInputSystem{});
    }
    // SyncUiNodes before UpdateUi, and again before LayoutUi and ComposeUi (each edge written once, as the later
    // System's after).
    r.AddSystem<&SyncUiNodes>(InSet(std::string(SyncUiNodesSystem::kName), options.inputSchedule, options.inputStage, {}));
    afterInput.push_back(SyncUiNodesSystem{});
    // The author's appearance and pointer defaults files read before UpdateUi.
    WorldAsset::RegisterAuthorOverlay<Ui::UiAppearance, Ui::UiAppearancePatch, &Ui::ApplyUiAppearance>(
        r, {.value = "UiAppearance", .state = "UiAppearanceState", .source = "UiAppearanceSource"}, options.appearance,
        InSet(std::string(LoadUiAppearanceSystem::kName), options.inputSchedule, options.inputStage, {}));
    if (!options.appearance.empty()) afterInput.push_back(LoadUiAppearanceSystem{});
    WorldAsset::RegisterAuthorOverlay<Ui::UiPointerDefaults, Ui::UiPointerDefaultsPatch, &Ui::ApplyUiPointerDefaults>(
        r, {.value = "UiPointerDefaults", .state = "UiPointerDefaultsState", .source = "UiPointerDefaultsSource"},
        options.pointerDefaults,
        InSet(std::string(LoadUiPointerDefaultsSystem::kName), options.inputSchedule, options.inputStage, {}));
    if (!options.pointerDefaults.empty()) afterInput.push_back(LoadUiPointerDefaultsSystem{});
    // The pointer's events of this frame: after picking's hover set when picking runs on the same stage. On an
    // earlier stage UpdateUi reads this frame's events, on a later one the last frame's (a Message waits for its
    // reader).
    const WorldPicking::PickingOptions& picking = WorldPicking::PickingOptionsOf(setup);
    std::vector<Kernel::OrderTarget> afterPicking = afterInput;
    if (picking.schedule == options.inputSchedule && picking.stage == options.inputStage) {
        afterPicking.push_back(WorldPicking::PickingHoverSet{});
    }
    r.Resource<UiPointerFrames>({.name = "UiPointerFrames"});
    r.Resource<UiReuse>({.name = "UiReuse"});
    r.AddSystem<&CollectUiPointer>(InSet(std::string(CollectUiPointerSystem::kName), options.inputSchedule,
                                         options.inputStage, std::move(afterPicking)));
    afterInput.push_back(CollectUiPointerSystem{});
    // Until the author's appearance and pointer defaults are usable no root takes input (none is drawn).
    Kernel::SystemOptions update =
        InSet(std::string(UpdateUiSystem::kName), options.inputSchedule, options.inputStage, std::move(afterInput));
    update.mounts.front().conditions.push_back(Kernel::Condition<&UiDataUsable>("UiDataUsable"));
    r.AddSystem<&UpdateUi>(std::move(update));
    // Input and composition in one stage (the author's choice): the second sync after the update, so the frame starts
    // with SyncUiNodes and the update before the layout.
    std::vector<Kernel::OrderTarget> beforeLayout;
    if (options.inputSchedule == options.composeSchedule && options.inputStage == options.composeStage) {
        beforeLayout.push_back(UpdateUiSystem{});
    }
    r.AddSystem<&SyncUiNodesForLayout>(InSet(std::string(SyncUiNodesForLayoutSystem::kName), options.composeSchedule,
                                             options.composeStage, std::move(beforeLayout)));
    r.AddSystem<&LayoutUi>(InSet(std::string(LayoutUiSystem::kName), options.composeSchedule, options.composeStage,
                                 {Camera::UpdateSet{}, SyncUiNodesForLayoutSystem{}}));
    r.AddSystem<&ComposeUi>(InSet(std::string(ComposeUiSystem::kName), options.composeSchedule, options.composeStage,
                                  {Camera::UpdateSet{}, LayoutUiSystem{}}));
    // The UI backend, in picking's backend set: after this frame's spawn and before UpdateUi writes the roots' camera
    // and viewport again, so it reads one layout, the last one drawn; on the compose stage only, after it is drawn.
    Kernel::SystemOptions pick;
    pick.name = std::string(PickUiNodesSystem::kName);
    Kernel::Mount pickMount = WorldPicking::BackendMount(setup);
    if (picking.schedule == options.inputSchedule && picking.stage == options.inputStage) {
        pickMount.after.push_back(SyncUiNodesSystem{});
        pickMount.before.push_back(UpdateUiSystem{});
    } else if (picking.schedule == options.composeSchedule && picking.stage == options.composeStage) {
        pickMount.after.push_back(ComposeUiSystem{});
    }
    pick.mounts.push_back(std::move(pickMount));
    r.AddSystem<&PickUiNodes>(std::move(pick));
    setup.Prepare([appearance = std::move(engine).value(), asset = options.appearance,
                   pointer = enginePointer.value(), pointerAsset = options.pointerDefaults](
                      Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        PutIfAbsent(world, Ui::UiInput{});
        PutIfAbsent(world, Ui::UiText{});
        // Without an author's file the engine's is what the roots are drawn with from the first frame (one the author
        // put before stays, as UiInput and UiText do); the state and the source follow the options.
        WorldAsset::PutAuthorOverlay(world, appearance, asset);
        WorldAsset::PutAuthorOverlay(world, pointer, pointerAsset);
        world.SetResource(UiPointerFrames{});
        world.SetResource(UiReuse{});
        return {};
    });
}

} // namespace GYO::Engine::WorldUi
