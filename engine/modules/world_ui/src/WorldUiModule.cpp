#include "engine/world_ui/WorldUiModule.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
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
#include "engine/ui/UiDocumentCodec.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/window/Window.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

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
struct ResolveUiNodesSystem final {
    static constexpr std::string_view kName = "ResolveUiNodes";
};
struct LayoutUiNodesSystem final {
    static constexpr std::string_view kName = "LayoutUiNodes";
};
struct ComposeUiSystem final {
    static constexpr std::string_view kName = "ComposeUi";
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

bool AnyEditing(Kernel::Query<Kernel::Read<Ui::UiRootState>>& states) {
    bool editing = false;
    states.ForEach(
        [&editing](Kernel::EntityId, const Ui::UiRootState& state) {
            if (state.runtime && !state.runtime->InteractionState().editingElement.empty()) editing = true;
        });
    return editing;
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

// The default mapping (UI-6): input's Messages of the frame, merged by the time they happened (the types are read
// apart and their order is not kept, IN-1), and its pointer state -> UiInput.
SystemResult MapUiInput(Kernel::MessageReader<Input::KeyboardInput> keys,
                        Kernel::MessageReader<Input::TextComposition> compositions,
                        Kernel::MessageReader<Input::TextCommitted> commits,
                        Kernel::Res<Input::ButtonInput<Input::MouseButton>> buttons,
                        Kernel::Res<Input::CursorPosition> cursor, Kernel::Res<Window::Clipboard> clipboard,
                        Kernel::Query<Kernel::Read<Ui::UiRootState>> states, Kernel::Local<UiInputMapState> memory,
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

    const bool editing = AnyEditing(states);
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
            MapKey(*event.key, editing, paste, input);
        }
    }
    memory->composing = composing;

    input.pointerAvailable = cursor->position.has_value();
    if (cursor->position) input.pointerPixels = *cursor->position;
    input.pointerPrimaryPressed = buttons->JustPressed(Input::MouseButton::Left);
    input.pointerPrimaryHeld = buttons->Pressed(Input::MouseButton::Left);
    input.pointerPrimaryReleased = buttons->JustReleased(Input::MouseButton::Left);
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

// What a composition leaves in the state: nothing drawn, no field edited, none left out.
void ClearFrame(Ui::UiRootState& state) {
    state.drawList.commands.clear();
    state.editArea.reset();
    state.skipped.clear();
}

// Brings the root's runtime to its document and canvas. False: nothing to run this frame (not loaded, or failed).
bool Prepare(const Ui::UiRoot& root, const std::shared_ptr<const Ui::UiDocument>& document, Ui::UiRootState& state) {
    if (document == nullptr) {
        state.runtime.reset();
        ClearFrame(state);
        return false;
    }
    if (!state.runtime || state.runtime->Document() != document) {
        state.runtime.emplace();
        auto initialized = state.runtime->Initialize(document);
        if (!initialized) {
            state.runtime.reset();
            state.failure = std::move(initialized).error();
            return false;
        }
    }
    if (state.runtime->InteractionState().activeCanvas != root.canvas) {
        auto activated = state.runtime->ActivateCanvas(root.canvas);
        if (!activated) {
            state.failure = std::move(activated).error();
            return false;
        }
    }
    state.runtime->SetTextFilter(root.filter);
    return true;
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

SystemResult UpdateUi(Kernel::Query<Kernel::Read<Ui::UiRoot>, Kernel::Write<Ui::UiRootState>> roots,
                      Kernel::Query<Kernel::Read<Ui::UiBindings>> bindings, CameraQuery cameras, TargetQuery targets,
                      Kernel::Res<Ui::UiInput> input, Kernel::Res<WorldAsset::AssetView> assets,
                      Kernel::ResMut<Ui::UiText> text, Kernel::MessageWriter<Ui::UiAction> actions) {
    roots.ForEach([&](const Kernel::EntityId id, const Ui::UiRoot& root, Kernel::Mut<Ui::UiRootState> stateMut) {
        Ui::UiRootState& state = stateMut.Get();
        state.failure.reset();
        if (!Prepare(root, DocumentOf(root.document, *assets), state)) return;
        const std::optional<CameraView> camera = CameraOf(root, cameras, targets);
        if (!camera) {
            state.camera.reset();
            return;
        }
        SetViewport(*camera, state);
        // The frame's input in this root's viewport: logical pixels of the window -> physical pixels of the viewport.
        Ui::UiInput local;
        if (root.acceptsInput) {
            local = *input;
            local.pointerPixels = {local.pointerPixels.x * state.scaleFactor - state.viewportPosition.x,
                                   local.pointerPixels.y * state.scaleFactor - state.viewportPosition.y};
        }
        auto updated = state.runtime->Update(local, BindingsOf(bindings, id), state.viewport, text.Get());
        if (!updated) {
            state.failure = std::move(updated).error();
            return;
        }
        for (Ui::UiActionEvent& event : updated.value()) {
            actions.Send(Ui::UiAction{id, std::move(event.action), std::move(event.sourceElement), std::move(event.payload)});
        }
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

// The element entities of root shown in the last layout, in draw order.
std::vector<Ui::UiLaidOutElement> LaidOut(LaidOutQuery& nodes, const Kernel::EntityId root) {
    std::vector<std::pair<std::size_t, Ui::UiLaidOutElement>> shown;
    nodes.ForEach([&](Kernel::EntityId, const Ui::UiNode& node, const Ui::UiNodeReads& reads,
                      const Ui::UiComputedNode& computed) {
        if (node.root != root || !computed.shown || !node.element) return;
        shown.push_back({computed.drawOrder, {node.element.get(), computed.boundsPixels, computed.clipPixels, &reads}});
    });
    std::sort(shown.begin(), shown.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<Ui::UiLaidOutElement> ordered;
    ordered.reserve(shown.size());
    for (auto& [order, element] : shown) ordered.push_back(element);
    return ordered;
}

SystemResult ComposeUi(Kernel::Query<Kernel::Read<Ui::UiRoot>, Kernel::Write<Ui::UiRootState>> roots,
                       LaidOutQuery nodes, Kernel::Res<WorldAsset::AssetView> assets,
                       Kernel::Res<WorldAsset::AssetRequests> requests, Kernel::ResMut<Ui::UiText> textMut,
                       Kernel::Local<UiRequestState> requestState,
                       Kernel::ResMut<Input::TextInputRequest> textInputRequest) {
    Ui::UiText& text = textMut.Get();
    std::optional<Input::TextInputRequest> wish;
    roots.ForEach([&](const Kernel::EntityId id, const Ui::UiRoot& root, Kernel::Mut<Ui::UiRootState> stateMut) {
        Ui::UiRootState& state = stateMut.Get();
        // The skipped elements are the layout's (LayoutUiNodes, this frame).
        state.drawList.commands.clear();
        state.editArea.reset();
        if (!Prepare(root, DocumentOf(root.document, *assets), state)) return;
        // LayoutUiNodes found no camera for the root this frame.
        if (!state.camera) return;
        const std::vector<Ui::UiLaidOutElement> elements = LaidOut(nodes, id);
        auto composed = state.runtime->ComposeLaidOut(elements, state.viewport, text);
        if (!composed) {
            state.failure = std::move(composed).error();
            return;
        }
        Ui::UiFrame frame = std::move(composed).value();
        state.drawList = std::move(frame.drawList);
        state.editArea = frame.editArea;
        RequestTextures(state.drawList, *requests, state);
        if (state.editArea && !wish) wish = RequestFor(state);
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

// ---- LayoutUiNodes: where each element is, into its UiComputedNode (one layout: Ui::LayoutUiNodes, the same-frame
// query, UI-10)

using ChildrenQuery = Kernel::Query<Kernel::Read<Kernel::Children>>;
using NodesQuery = Kernel::Query<Kernel::Read<Ui::UiNode>>;
using RowsQuery = Kernel::Query<Kernel::Read<Ui::UiListRow>>;
using ListItemsQuery = Kernel::Query<Kernel::Read<Ui::UiListItems>>;

[[nodiscard]] bool SameRect(const Math::Rect a, const Math::Rect b) noexcept {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

[[nodiscard]] bool SameComputed(const Ui::UiComputedNode& a, const Ui::UiComputedNode& b) noexcept {
    return a.shown == b.shown && a.drawOrder == b.drawOrder && SameRect(a.boundsPixels, b.boundsPixels) &&
           SameRect(a.clipPixels, b.clipPixels);
}

SystemResult LayoutUiNodes(Kernel::Query<Kernel::Read<Ui::UiRoot>, Kernel::Write<Ui::UiRootState>> roots,
                           Kernel::Query<Kernel::Read<Ui::UiBindings>> bindings, CameraQuery cameras,
                           TargetQuery targets, Kernel::Res<WorldAsset::AssetView> assets,
                           Kernel::ResMut<Ui::UiText> text, ChildrenQuery children, NodesQuery nodes, RowsQuery rows,
                           ListItemsQuery listItems, Kernel::Query<Kernel::Write<Ui::UiComputedNode>> computed) {
    const Ui::UiNodeQueries queries{children, nodes, rows, listItems};
    std::unordered_map<Kernel::EntityId, Ui::UiComputedNode> laidOut;
    roots.ForEach([&](const Kernel::EntityId id, const Ui::UiRoot& root, Kernel::Mut<Ui::UiRootState> stateMut) {
        Ui::UiRootState& state = stateMut.Get();
        state.skipped.clear();
        const std::optional<CameraView> camera = CameraOf(root, cameras, targets);
        if (!camera) {
            state.camera.reset();
            return;
        }
        SetViewport(*camera, state);
        if (state.spawnedDocument == nullptr) return;
        AddFonts(root, *assets, text.Get(), state);
        auto layout = Ui::LayoutUiNodes(queries, id, *state.spawnedDocument, BindingsOf(bindings, id), state.viewport,
                                        text.Get());
        if (!layout) {
            state.failure = std::move(layout).error();
            return;
        }
        for (const Ui::UiEvaluatedElement& element : layout.value().elements) {
            laidOut[element.node] = Ui::UiComputedNode{element.boundsPixels, element.clipPixels, element.drawOrder, true};
        }
        state.skipped = std::move(layout.value().skipped);
    });
    computed.ForEach([&](const Kernel::EntityId id, Kernel::Mut<Ui::UiComputedNode> cell) {
        const auto found = laidOut.find(id);
        const Ui::UiComputedNode next = found != laidOut.end() ? found->second : Ui::UiComputedNode{};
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

// The element of a document's canvas with this id, in the children and the list templates (the ids are unique in a
// document that validated).
const Ui::UiElement* FindElement(const std::vector<Ui::UiElement>& elements, const std::string_view id) {
    for (const Ui::UiElement& element : elements) {
        if (element.id == id) return &element;
        if (const Ui::UiElement* found = FindElement(element.itemTemplate, id)) return found;
        if (const Ui::UiElement* found = FindElement(element.children, id)) return found;
    }
    return nullptr;
}

const Ui::UiCanvas* FindCanvas(const Ui::UiDocument& document, const std::string_view id) {
    for (const Ui::UiCanvas& canvas : document.canvases) {
        if (canvas.id == id) return &canvas;
    }
    return nullptr;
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
struct Spawner final {
    Exclusive& world;
    Kernel::EntityId root;
    const Ui::UiDocument& document;
    const Ui::UiBindingTable& bindings;

    // element and what is below it under parent; its id into nodes unless null (a list's rows).
    SystemResult Element(const Kernel::EntityId parent, const Ui::UiElement& element,
                         const std::optional<std::size_t> row, NodeTable* nodes) {
        auto spawned = world.Spawn(Ui::UiNode{root, Ui::NodeElementOf(element), row}, Ui::UiNodeReads{},
                                   Ui::UiComputedNode{},
                                   Kernel::ChildOf{parent});
        if (!spawned) return Base::Err(std::move(spawned).error());
        const Kernel::EntityId id = *spawned;
        if (nodes != nullptr) nodes->emplace_back(element.id, id);
        if (element.type == Ui::UiElementType::FixedStepList) {
            // The rows' container first, so the rows come before the list's own children.
            auto container = world.Spawn(Ui::UiListItems{}, Kernel::ChildOf{id});
            if (!container) return Base::Err(std::move(container).error());
            if (const std::optional<std::size_t> count = RowCount(element, document, bindings)) {
                if (auto grown = Rows(*container, element, 0, *count); !grown) return grown;
            }
        }
        for (const Ui::UiElement& child : element.children) {
            if (auto done = Element(id, child, row, nodes); !done) return done;
        }
        return {};
    }

    // Rows [from, to) of list at the tail of its container.
    SystemResult Rows(const Kernel::EntityId container, const Ui::UiElement& list, const std::size_t from,
                      const std::size_t to) {
        for (std::size_t index = from; index < to; ++index) {
            auto row = world.Spawn(Ui::UiListRow{index}, Kernel::ChildOf{container});
            if (!row) return Base::Err(std::move(row).error());
            for (const Ui::UiElement& item : list.itemTemplate) {
                if (auto done = Element(*row, item, index, nullptr); !done) return done;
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
SystemResult SyncRows(Spawner& spawner, const Kernel::EntityId list, const Ui::UiElement& element) {
    const std::optional<std::size_t> count = RowCount(element, spawner.document, spawner.bindings);
    if (!count) return {};
    auto children = ChildrenOf(spawner.world, list);
    if (!children) return Base::Err(std::move(children).error());
    if (children.value().empty()) return {};
    const Kernel::EntityId container = children.value().front();
    auto rows = ChildrenOf(spawner.world, container);
    if (!rows) return Base::Err(std::move(rows).error());
    const std::size_t have = rows.value().size();
    if (*count > have) return spawner.Rows(container, element, have, *count);
    for (std::size_t index = *count; index < have; ++index) {
        if (auto gone = spawner.world.Despawn(rows.value()[index]); !gone) return Base::Err(std::move(gone).error());
    }
    return {};
}

// SyncUiNodes (two Systems, one mount each: SyncUiNodes before UpdateUi, SyncUiNodesForLayout before ResolveUiNodes,
// so the rows a list's binding asks for in Update are there when the frame is laid out): each root's elements spawned for its document and canvas, spawned
// again whole when either changes (the document reloaded included; Bevy's world_asset_spawner despawns and spawns
// again, bevy_world_serialization/src/world_asset_spawner.rs:365-372), despawned when the document is not loaded or
// the entity is no longer a root; each list's rows brought to its binding. Its changes are made now (ExclusiveWorld):
// a stage has no sync point of its own before its end, and the Systems after it in the stage read the entities.
SystemResult SyncNodes(Exclusive& world) {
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
        std::string list;
    };
    std::vector<NodeRef> nodes;
    world.ReadColumn<Ui::UiNode>([&nodes](const Kernel::EntityId id, Kernel::ChangeStamp, Kernel::ChangeStamp,
                                          const Ui::UiNode& node) {
        const bool list = node.element->type == Ui::UiElementType::FixedStepList;
        nodes.push_back({id, node.root, list ? node.element->id : std::string()});
    });

    // The elements of an entity that is no longer a root (its UiRoot removed); a despawned root takes its own.
    for (const NodeRef& node : nodes) {
        const bool rooted = std::any_of(roots.begin(), roots.end(), [&node](const RootRef& root) { return root.id == node.root; });
        if (rooted) continue;
        if (auto gone = world.Despawn(node.id); !gone) return Base::Err(std::move(gone).error());
    }

    for (const RootRef& root : roots) {
        auto spawned = world.Read<Ui::UiRootState>(root.id, [](const Ui::UiRootState& state) {
            return std::make_pair(state.spawnedDocument, state.spawnedCanvas);
        });
        if (!spawned) return Base::Err(std::move(spawned).error());
        if (!spawned.value()) continue;
        auto shown = world.Read<WorldAsset::AssetView>([&root](const WorldAsset::AssetView& assets) {
            return DocumentOf(root.document, assets);
        });
        if (!shown) return Base::Err(std::move(shown).error());
        const std::shared_ptr<const Ui::UiDocument> document = shown.value().value_or(nullptr);
        auto table = world.Read<Ui::UiBindings>(root.id, [](const Ui::UiBindings& bindings) { return bindings.Table(); });
        if (!table) return Base::Err(std::move(table).error());
        const Ui::UiBindingTable bindings = std::move(table).value().value_or(Ui::UiBindingTable{});

        const auto& [spawnedDocument, spawnedCanvas] = *spawned.value();
        if (document == spawnedDocument && (document == nullptr || root.canvas == spawnedCanvas)) {
            if (document == nullptr) continue;
            Spawner spawner{world, root.id, *document, bindings};
            for (const NodeRef& node : nodes) {
                if (node.root != root.id || node.list.empty()) continue;
                const Ui::UiCanvas* canvas = FindCanvas(*document, spawnedCanvas);
                const Ui::UiElement* element = canvas != nullptr ? FindElement(canvas->children, node.list) : nullptr;
                if (element == nullptr) continue;
                if (auto synced = SyncRows(spawner, node.id, *element); !synced) return synced;
            }
            continue;
        }

        if (auto gone = DespawnElements(world, root.id); !gone) return gone;
        NodeTable spawnedNodes;
        // A document that does not validate, or a canvas it does not have, spawns nothing (UI-3); the failure is the
        // runtime's to tell this frame (UiRootState::failure).
        const Ui::UiCanvas* canvas = nullptr;
        if (document != nullptr && Ui::UiDocumentCodec::Validate(*document)) canvas = FindCanvas(*document, root.canvas);
        if (canvas != nullptr) {
            Spawner spawner{world, root.id, *document, bindings};
            for (const Ui::UiElement& element : canvas->children) {
                if (auto done = spawner.Element(root.id, element, std::nullopt, &spawnedNodes); !done) return done;
            }
        }
        auto recorded = world.Modify<Ui::UiRootState>(root.id, [&](Ui::UiRootState& state) {
            state.spawnedDocument = document;
            state.spawnedCanvas = document != nullptr ? root.canvas : std::string();
            state.nodes = std::move(spawnedNodes);
        });
        if (!recorded) return Base::Err(std::move(recorded).error());
    }
    return {};
}

SystemResult SyncUiNodes(Exclusive world) { return SyncNodes(world); }
SystemResult SyncUiNodesForLayout(Exclusive world) { return SyncNodes(world); }

// ---- ResolveUiNodes: what each element reads, into its UiNodeReads

using NodeQuery = Kernel::Query<Kernel::Read<Ui::UiNode>, Kernel::Write<Ui::UiNodeReads>>;

bool SameReads(const Ui::UiNodeReads& a, const Ui::UiNodeReads& b) {
    const bool sameFailure = a.failure.has_value() == b.failure.has_value() &&
        (!a.failure || (a.failure->code == b.failure->code && a.failure->message == b.failure->message));
    return sameFailure && a.color == b.color && a.text == b.text && a.textColor == b.textColor && a.value == b.value;
}

// Walks a root's elements from the root down; a row's elements read the row's list item.
struct ReadsWalk final {
    const Ui::UiDocument& document;
    const Ui::UiBindingTable& bindings;
    NodeQuery& nodes;
    ChildrenQuery& children;
    RowsQuery& rows;

    void Below(const Kernel::EntityId parent, const Ui::UiListItem* item) {
        const Kernel::Children* list = children.Get<Kernel::Children>(parent);
        if (list == nullptr) return;
        for (const Kernel::EntityId child : *list) {
            if (nodes.Contains(child)) Visit(child, item);
        }
    }

    void Visit(const Kernel::EntityId id, const Ui::UiListItem* item) {
        const Ui::UiNode& node = *nodes.Get<Ui::UiNode>(id);
        auto resolved = Ui::ResolveUiNodeReads(*node.element, item, document, bindings);
        Ui::UiNodeReads reads;
        if (resolved) {
            reads = std::move(resolved).value();
        } else {
            reads.failure = std::move(resolved).error();
        }
        // Written only when it changes, so Changed<UiNodeReads> tells a change.
        if (!SameReads(*nodes.Get<Ui::UiNodeReads>(id), reads)) nodes.GetMut<Ui::UiNodeReads>(id).Get() = std::move(reads);
        const Ui::UiNodeReads& now = *nodes.Get<Ui::UiNodeReads>(id);
        if (node.element->type == Ui::UiElementType::FixedStepList && !now.failure) {
            const Ui::UiList& list = std::get<Ui::UiList>(*now.value);
            const Kernel::Children* below = children.Get<Kernel::Children>(id);
            if (below != nullptr && !below->empty()) {
                if (const Kernel::Children* rowList = children.Get<Kernel::Children>((*below)[0])) {
                    for (const Kernel::EntityId row : *rowList) {
                        const Ui::UiListRow* at = rows.Get<Ui::UiListRow>(row);
                        if (at == nullptr || at->index >= list.items.size()) continue;
                        Below(row, &list.items[at->index]);
                    }
                }
            }
        }
        Below(id, item);
    }
};

SystemResult ResolveUiNodes(Kernel::Query<Kernel::Read<Ui::UiRoot>, Kernel::Read<Ui::UiRootState>> roots,
                            Kernel::Query<Kernel::Read<Ui::UiBindings>> bindings, NodeQuery nodes,
                            ChildrenQuery children, RowsQuery rows) {
    roots.ForEach([&](const Kernel::EntityId id, const Ui::UiRoot&, const Ui::UiRootState& state) {
        if (!state.spawnedDocument) return;
        const Ui::UiBindingTable table = BindingsOf(bindings, id);
        ReadsWalk{*state.spawnedDocument, table, nodes, children, rows}.Below(id, nullptr);
    });
    return {};
}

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
    r.Message<Ui::UiAction>({.name = "UiAction"});
    r.Resource<Ui::UiInput>({.name = "UiInput"});
    r.Resource<Ui::UiText>({.name = "UiText"});
    r.Set({.name = std::string(UiSet::kName), .schedule = options.inputSchedule});
    if (options.composeSchedule != options.inputSchedule) {
        r.Set({.name = std::string(UiSet::kName), .schedule = options.composeSchedule});
    }
    std::vector<Kernel::OrderTarget> afterInput{Input::InputSet{}};
    if (options.defaultInputMapping) {
        r.AddSystem<&MapUiInput>(InSet(std::string(MapUiInputSystem::kName), options.inputSchedule, options.inputStage, afterInput));
        afterInput.push_back(MapUiInputSystem{});
    }
    // SyncUiNodes before UpdateUi, and again before ResolveUiNodes and ComposeUi.
    Kernel::SystemOptions sync = InSet(std::string(SyncUiNodesSystem::kName), options.inputSchedule, options.inputStage, {});
    sync.mounts.front().before.push_back(UpdateUiSystem{});
    r.AddSystem<&SyncUiNodes>(std::move(sync));
    Kernel::SystemOptions syncAgain = InSet(std::string(SyncUiNodesForLayoutSystem::kName), options.composeSchedule,
                                            options.composeStage, {});
    syncAgain.mounts.front().before.push_back(ResolveUiNodesSystem{});
    r.AddSystem<&SyncUiNodesForLayout>(std::move(syncAgain));
    r.AddSystem<&UpdateUi>(InSet(std::string(UpdateUiSystem::kName), options.inputSchedule, options.inputStage,
                                 std::move(afterInput)));
    Kernel::SystemOptions resolve = InSet(std::string(ResolveUiNodesSystem::kName), options.composeSchedule,
                                          options.composeStage, {SyncUiNodesForLayoutSystem{}});
    resolve.mounts.front().before.push_back(LayoutUiNodesSystem{});
    r.AddSystem<&ResolveUiNodes>(std::move(resolve));
    Kernel::SystemOptions layout = InSet(std::string(LayoutUiNodesSystem::kName), options.composeSchedule,
                                         options.composeStage, {Camera::UpdateSet{}, ResolveUiNodesSystem{}});
    layout.mounts.front().before.push_back(ComposeUiSystem{});
    r.AddSystem<&LayoutUiNodes>(std::move(layout));
    r.AddSystem<&ComposeUi>(InSet(std::string(ComposeUiSystem::kName), options.composeSchedule, options.composeStage,
                                  {Camera::UpdateSet{}, LayoutUiNodesSystem{}}));
    setup.Prepare([](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        PutIfAbsent(world, Ui::UiInput{});
        PutIfAbsent(world, Ui::UiText{});
        return {};
    });
}

} // namespace GYO::Engine::WorldUi
