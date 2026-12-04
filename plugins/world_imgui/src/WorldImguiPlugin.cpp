#include "plugins/world_imgui/WorldImguiPlugin.hpp"

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "engine/base/Result.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/input/Input.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/os/Files.hpp"
#include "engine/window/Window.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "plugins/imgui/ImguiFont.hpp"
#include "plugins/imgui/ImguiFrame.hpp"

namespace GYO::Plugins::WorldImgui {

namespace {

namespace In = Engine::Input;
namespace Win = Engine::Window;
namespace Cam = Engine::Camera;
namespace Img = Plugins::Imgui;

using SystemResult = Engine::Base::Result<void, Kernel::KernelError>;

const WorldImguiOptions& OptionsOf(const WorldImguiOptions* given) {
    static const WorldImguiOptions defaults{};
    return given != nullptr ? *given : defaults;
}

// ---- The context

// What Dear ImGui's callbacks reach through the context's user data (they get no World): the clipboard, the copies
// and the input method's place. On the heap, so its address stays when the Resource that owns it is moved.
struct ContextState final {
    std::uint64_t id = 0;
    std::uint64_t nextTexture = 1;
    // The context that was current when ImguiBegin made this one current (given back by ImguiEnd).
    ImGuiContext* previous = nullptr;
    bool begun = false;
    // window's Clipboard mirror, for Dear ImGui's paste.
    std::string clipboard;
    // Dear ImGui's copies of this frame (CopyToClipboard).
    std::vector<std::string> copies;
    // What Dear ImGui last told the platform about the input method, and whether it changed since ImguiEnd last wrote
    // input's TextInputRequest.
    ImGuiPlatformImeData ime{};
    bool imeChanged = false;
    // The chosen camera of this frame and its viewport's top-left corner, in logical pixels of the window.
    std::optional<std::uint64_t> camera;
    ImVec2 viewportOrigin{0.0F, 0.0F};
    // Dear ImGui keeps a pointer to the file name.
    std::string settingsFile;
};

const char* GetClipboard(ImGuiContext*) {
    const auto* state = static_cast<const ContextState*>(ImGui::GetPlatformIO().Platform_ClipboardUserData);
    return state->clipboard.c_str();
}

void SetClipboard(ImGuiContext*, const char* text) {
    auto* state = static_cast<ContextState*>(ImGui::GetPlatformIO().Platform_ClipboardUserData);
    state->copies.emplace_back(text != nullptr ? text : "");
}

void SetImeData(ImGuiContext*, ImGuiViewport*, ImGuiPlatformImeData* data) {
    auto* state = static_cast<ContextState*>(ImGui::GetPlatformIO().Platform_ImeUserData);
    state->ime = *data;
    state->imeChanged = true;
}

std::uint64_t NextContextId() {
    static std::atomic<std::uint64_t> next{1};
    return next.fetch_add(1);
}

// world_imgui's Resource: this World's Dear ImGui context, destroyed with it.
class ImguiContext final {
public:
    ImguiContext() = default;
    explicit ImguiContext(const WorldImguiOptions& options) : state_(std::make_unique<ContextState>()) {
        state_->id = NextContextId();
        ImGuiContext* previous = ImGui::GetCurrentContext();
        context_ = ImGui::CreateContext();
        ImGui::SetCurrentContext(context_);
        ImGuiIO& io = ImGui::GetIO();
        io.BackendPlatformName = "gyo_world_imgui";
        io.BackendRendererName = "gyo_imgui_render";
        // imgui_render makes and updates the textures from the asks (1.92's ImTextureData) and draws a command's
        // vertex offset (render's Draw2D::vertexOffset); the cursor's shape goes to window's WindowRequest.
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset |
                           ImGuiBackendFlags_HasMouseCursors;
        state_->settingsFile = SettingsFile(options);
        io.IniFilename = state_->settingsFile.empty() ? nullptr : state_->settingsFile.c_str();
        Img::AddToolFont(*io.Fonts, options.fontSize);
        ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
        platform.Platform_ClipboardUserData = state_.get();
        platform.Platform_GetClipboardTextFn = &GetClipboard;
        platform.Platform_SetClipboardTextFn = &SetClipboard;
        platform.Platform_ImeUserData = state_.get();
        platform.Platform_SetImeDataFn = &SetImeData;
        ImGui::SetCurrentContext(previous);
    }
    ImguiContext(ImguiContext&& other) noexcept
        : context_(std::exchange(other.context_, nullptr)), state_(std::move(other.state_)) {}
    ImguiContext& operator=(ImguiContext&& other) noexcept {
        if (this != &other) {
            Destroy();
            context_ = std::exchange(other.context_, nullptr);
            state_ = std::move(other.state_);
        }
        return *this;
    }
    ImguiContext(const ImguiContext&) = delete;
    ImguiContext& operator=(const ImguiContext&) = delete;
    ~ImguiContext() { Destroy(); }

    [[nodiscard]] ImGuiContext* Context() const noexcept { return context_; }
    [[nodiscard]] ContextState& State() const noexcept { return *state_; }

    // Where Dear ImGui keeps its windows' places; empty: nowhere (section 4.2, point 10).
    static std::string SettingsFile(const WorldImguiOptions& options) {
        if (options.settingsDirectory) {
            return options.settingsDirectory->empty() ? std::string() : *options.settingsDirectory + "/imgui.ini";
        }
        if (options.settingsApplication.empty()) return {};
        auto directory = Engine::OS::Files::UserDataDirectory(options.settingsOrganization, options.settingsApplication);
        if (!directory) return {};
        return *directory + "/imgui.ini";
    }

private:
    void Destroy() noexcept {
        if (context_ == nullptr) return;
        // DestroyContext gives the thread back the context that was current, or none when it was this one.
        ImGui::DestroyContext(context_);
        context_ = nullptr;
    }

    ImGuiContext* context_ = nullptr;
    std::unique_ptr<ContextState> state_;
};

void HashValue(Kernel::Hasher&, const ImguiContext&) {}

// ---- ImguiBegin

ImGuiKey LetterOrDigit(const char32_t character) {
    if (character >= U'a' && character <= U'z') return static_cast<ImGuiKey>(ImGuiKey_A + (character - U'a'));
    if (character >= U'A' && character <= U'Z') return static_cast<ImGuiKey>(ImGuiKey_A + (character - U'A'));
    if (character >= U'0' && character <= U'9') return static_cast<ImGuiKey>(ImGuiKey_0 + (character - U'0'));
    return ImGuiKey_None;
}

ImGuiKey ByPlace(const In::KeyCode code) {
    using K = In::KeyCode;
    const auto value = static_cast<std::uint16_t>(code);
    if (value >= static_cast<std::uint16_t>(K::A) && value <= static_cast<std::uint16_t>(K::Z)) {
        return static_cast<ImGuiKey>(ImGuiKey_A + (value - static_cast<std::uint16_t>(K::A)));
    }
    if (value >= static_cast<std::uint16_t>(K::Digit1) && value <= static_cast<std::uint16_t>(K::Digit9)) {
        return static_cast<ImGuiKey>(ImGuiKey_1 + (value - static_cast<std::uint16_t>(K::Digit1)));
    }
    if (value >= static_cast<std::uint16_t>(K::F1) && value <= static_cast<std::uint16_t>(K::F12)) {
        return static_cast<ImGuiKey>(ImGuiKey_F1 + (value - static_cast<std::uint16_t>(K::F1)));
    }
    if (value >= static_cast<std::uint16_t>(K::F13) && value <= static_cast<std::uint16_t>(K::F24)) {
        return static_cast<ImGuiKey>(ImGuiKey_F13 + (value - static_cast<std::uint16_t>(K::F13)));
    }
    if (value >= static_cast<std::uint16_t>(K::Numpad1) && value <= static_cast<std::uint16_t>(K::Numpad9)) {
        return static_cast<ImGuiKey>(ImGuiKey_Keypad1 + (value - static_cast<std::uint16_t>(K::Numpad1)));
    }
    switch (code) {
    case K::Digit0: return ImGuiKey_0;
    case K::Enter: return ImGuiKey_Enter;
    case K::Escape: return ImGuiKey_Escape;
    case K::Backspace: return ImGuiKey_Backspace;
    case K::Tab: return ImGuiKey_Tab;
    case K::Space: return ImGuiKey_Space;
    case K::Minus: return ImGuiKey_Minus;
    case K::Equal: return ImGuiKey_Equal;
    case K::BracketLeft: return ImGuiKey_LeftBracket;
    case K::BracketRight: return ImGuiKey_RightBracket;
    case K::Backslash: return ImGuiKey_Backslash;
    case K::IntlHash: return ImGuiKey_Backslash;
    case K::Semicolon: return ImGuiKey_Semicolon;
    case K::Quote: return ImGuiKey_Apostrophe;
    case K::Backquote: return ImGuiKey_GraveAccent;
    case K::Comma: return ImGuiKey_Comma;
    case K::Period: return ImGuiKey_Period;
    case K::Slash: return ImGuiKey_Slash;
    case K::CapsLock: return ImGuiKey_CapsLock;
    case K::PrintScreen: return ImGuiKey_PrintScreen;
    case K::ScrollLock: return ImGuiKey_ScrollLock;
    case K::Pause: return ImGuiKey_Pause;
    case K::Insert: return ImGuiKey_Insert;
    case K::Home: return ImGuiKey_Home;
    case K::PageUp: return ImGuiKey_PageUp;
    case K::Delete: return ImGuiKey_Delete;
    case K::End: return ImGuiKey_End;
    case K::PageDown: return ImGuiKey_PageDown;
    case K::ArrowRight: return ImGuiKey_RightArrow;
    case K::ArrowLeft: return ImGuiKey_LeftArrow;
    case K::ArrowDown: return ImGuiKey_DownArrow;
    case K::ArrowUp: return ImGuiKey_UpArrow;
    case K::NumLock: return ImGuiKey_NumLock;
    case K::NumpadDivide: return ImGuiKey_KeypadDivide;
    case K::NumpadMultiply: return ImGuiKey_KeypadMultiply;
    case K::NumpadSubtract: return ImGuiKey_KeypadSubtract;
    case K::NumpadAdd: return ImGuiKey_KeypadAdd;
    case K::NumpadEnter: return ImGuiKey_KeypadEnter;
    case K::Numpad0: return ImGuiKey_Keypad0;
    case K::NumpadDecimal: return ImGuiKey_KeypadDecimal;
    case K::IntlBackslash: return ImGuiKey_Oem102;
    case K::ContextMenu: return ImGuiKey_Menu;
    case K::ControlLeft: return ImGuiKey_LeftCtrl;
    case K::ShiftLeft: return ImGuiKey_LeftShift;
    case K::AltLeft: return ImGuiKey_LeftAlt;
    case K::SuperLeft: return ImGuiKey_LeftSuper;
    case K::ControlRight: return ImGuiKey_RightCtrl;
    case K::ShiftRight: return ImGuiKey_RightShift;
    case K::AltRight: return ImGuiKey_RightAlt;
    case K::SuperRight: return ImGuiKey_RightSuper;
    default: return ImGuiKey_None;
    }
}

bool IsNumpad(const In::KeyCode code) {
    const auto value = static_cast<std::uint16_t>(code);
    return value >= static_cast<std::uint16_t>(In::KeyCode::NumLock) &&
           value <= static_cast<std::uint16_t>(In::KeyCode::NumpadDecimal);
}

// As Dear ImGui's SDL3 backend (imgui_impl_sdl3.cpp, ImGui_ImplSDL3_KeyEventToImGuiKey): the keypad by its place,
// then letters and digits by the layout's character (a shortcut follows the layout: AZERTY's A key, where QWERTY's Q
// is, is ImGuiKey_A), then every other key by its place.
ImGuiKey KeyOf(const In::KeyboardInput& key) {
    if (!IsNumpad(key.keyCode)) {
        const ImGuiKey byCharacter = LetterOrDigit(key.character);
        if (byCharacter != ImGuiKey_None) return byCharacter;
    }
    return ByPlace(key.keyCode);
}

int ButtonOf(const In::MouseButton button) {
    switch (button) {
    case In::MouseButton::Left: return ImGuiMouseButton_Left;
    case In::MouseButton::Right: return ImGuiMouseButton_Right;
    case In::MouseButton::Middle: return ImGuiMouseButton_Middle;
    case In::MouseButton::Back: return 3;
    case In::MouseButton::Forward: return 4;
    }
    return -1;
}

void Modifiers(ImGuiIO& io, const In::KeyModifiers modifiers) {
    io.AddKeyEvent(ImGuiMod_Ctrl, modifiers.Has(In::KeyModifier::Control));
    io.AddKeyEvent(ImGuiMod_Shift, modifiers.Has(In::KeyModifier::Shift));
    io.AddKeyEvent(ImGuiMod_Alt, modifiers.Has(In::KeyModifier::Alt));
    io.AddKeyEvent(ImGuiMod_Super, modifiers.Has(In::KeyModifier::Super));
}

// One input event of the frame; the frame's events are fed in the order they happened (input's Message types are read
// apart, IN-1).
struct TimedEvent final {
    Engine::Time::TimePoint time{};
    enum class Kind : std::uint8_t { Key, Button, Moved, Left, Wheel, Text, FocusLost, Focus } kind = Kind::Key;
    const In::KeyboardInput* key = nullptr;
    const In::MouseButtonInput* button = nullptr;
    Engine::Math::Vec2 vector{};
    const std::string* text = nullptr;
    bool flag = false;
};

using CameraQuery = Kernel::Query<Kernel::Read<Cam::Camera>, Kernel::Read<Cam::ComputedCamera>>;
using TargetQuery = Kernel::Query<Kernel::Read<Cam::CameraTarget>>;

struct ChosenCamera final {
    Kernel::EntityId entity{};
    const Cam::ComputedCamera* computed = nullptr;
};

// The camera the UI is drawn over (section 4.2, point 6): ImguiCamera's, or the active camera on the main target
// with the largest (order, entity), as world_ui's default (Bevy's DefaultUiCamera). None when it is not valid.
std::optional<ChosenCamera> CameraOf(const ImguiCamera& wanted, CameraQuery& cameras, TargetQuery& targets) {
    std::optional<ChosenCamera> chosen;
    if (wanted.camera) {
        const Cam::ComputedCamera* computed = cameras.Get<Cam::ComputedCamera>(*wanted.camera);
        if (cameras.Get<Cam::Camera>(*wanted.camera) != nullptr && computed != nullptr) {
            chosen = ChosenCamera{*wanted.camera, computed};
        }
    } else {
        std::int32_t bestOrder = 0;
        cameras.ForEach([&](const Kernel::EntityId id, const Cam::Camera& camera, const Cam::ComputedCamera& computed) {
            if (!camera.active) return;
            const Cam::CameraTarget* target = targets.Get<Cam::CameraTarget>(id);
            if (target != nullptr && *target != Cam::kMainTarget) return;
            if (!chosen || camera.order > bestOrder || (camera.order == bestOrder && id > chosen->entity)) {
                chosen = ChosenCamera{id, &computed};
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

SystemResult ImguiBegin(Kernel::MessageReader<In::KeyboardInput> keys, Kernel::MessageReader<In::MouseButtonInput> buttons,
                        Kernel::MessageReader<In::CursorMoved> moved, Kernel::MessageReader<In::CursorLeft> left,
                        Kernel::MessageReader<In::MouseWheel> wheels, Kernel::MessageReader<In::TextCommitted> commits,
                        Kernel::MessageReader<In::KeyboardFocusLost> focusLost,
                        Kernel::MessageReader<In::InputEventsDropped> dropped,
                        Kernel::MessageReader<Win::WindowFocused> focused, Kernel::Res<Win::WindowState> window,
                        Kernel::Res<Win::Clipboard> clipboard, Kernel::Res<Engine::WorldTime::RealTime> time,
                        Kernel::Res<ImguiCamera> wanted, CameraQuery cameras, TargetQuery targets,
                        Kernel::ResMut<ImguiContext> owner) {
    ImguiContext& imgui = owner.Get();
    ContextState& state = imgui.State();
    if (state.begun) {
        // ImguiEnd did not run last frame (its stage was skipped): that frame is ended without drawing.
        ImGui::SetCurrentContext(imgui.Context());
        ImGui::EndFrame();
        ImGui::SetCurrentContext(state.previous);
    }
    state.previous = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(imgui.Context());
    state.begun = true;
    ImGuiIO& io = ImGui::GetIO();

    // The display: the camera's viewport in logical pixels; with no camera, the window (nothing is drawn).
    const std::optional<ChosenCamera> camera = CameraOf(*wanted, cameras, targets);
    if (camera) {
        const float scale = camera->computed->scaleFactor > 0.0F ? camera->computed->scaleFactor : 1.0F;
        const Cam::Viewport& viewport = camera->computed->viewport;
        state.camera = camera->entity;
        state.viewportOrigin = {static_cast<float>(viewport.position.x) / scale, static_cast<float>(viewport.position.y) / scale};
        io.DisplaySize = {static_cast<float>(viewport.size.x) / scale, static_cast<float>(viewport.size.y) / scale};
        io.DisplayFramebufferScale = {scale, scale};
    } else {
        state.camera.reset();
        state.viewportOrigin = {0.0F, 0.0F};
        const Engine::Math::Vec2 size = window->known ? window->LogicalSize() : Engine::Math::Vec2{};
        io.DisplaySize = {size.x, size.y};
        io.DisplayFramebufferScale = {window->scaleFactor, window->scaleFactor};
    }
    // Real time: the UI keeps moving while the game's time is paused. Dear ImGui needs a positive step; the first frame
    // has none (its backends take 1/60 then).
    io.DeltaTime = time->delta > 0 ? static_cast<float>(static_cast<double>(time->delta) * 1e-9) : 1.0F / 60.0F;
    state.clipboard = clipboard->text;

    std::vector<TimedEvent> events;
    for (const In::KeyboardInput* key : keys.Read()) events.push_back({key->time, TimedEvent::Kind::Key, key});
    for (const In::MouseButtonInput* b : buttons.Read()) {
        events.push_back({b->time, TimedEvent::Kind::Button, nullptr, b, b->position});
    }
    for (const In::CursorMoved* m : moved.Read()) events.push_back({m->time, TimedEvent::Kind::Moved, nullptr, nullptr, m->position});
    for (const In::CursorLeft* l : left.Read()) events.push_back({l->time, TimedEvent::Kind::Left});
    for (const In::MouseWheel* w : wheels.Read()) events.push_back({w->time, TimedEvent::Kind::Wheel, nullptr, nullptr, w->delta});
    for (const In::TextCommitted* t : commits.Read()) {
        events.push_back({t->time, TimedEvent::Kind::Text, nullptr, nullptr, {}, &t->text});
    }
    for (const In::KeyboardFocusLost* f : focusLost.Read()) events.push_back({f->time, TimedEvent::Kind::FocusLost});
    // Events were dropped: what was held is unknown, as after a focus loss (IN-3).
    for (const In::InputEventsDropped* d : dropped.Read()) events.push_back({d->time, TimedEvent::Kind::FocusLost});
    for (const Win::WindowFocused* f : focused.Read()) {
        events.push_back({f->time, TimedEvent::Kind::Focus, nullptr, nullptr, {}, nullptr, f->focused});
    }
    std::stable_sort(events.begin(), events.end(),
                     [](const TimedEvent& a, const TimedEvent& b) { return a.time < b.time; });

    const ImVec2 origin = state.viewportOrigin;
    const auto place = [origin](const Engine::Math::Vec2 p) { return ImVec2{p.x - origin.x, p.y - origin.y}; };
    for (const TimedEvent& event : events) {
        switch (event.kind) {
        case TimedEvent::Kind::Key: {
            Modifiers(io, event.key->modifiers);
            const ImGuiKey key = KeyOf(*event.key);
            if (key != ImGuiKey_None) io.AddKeyEvent(key, event.key->state == In::ButtonState::Pressed);
            break;
        }
        case TimedEvent::Kind::Button: {
            const ImVec2 at = place(event.vector);
            io.AddMousePosEvent(at.x, at.y);
            const int index = ButtonOf(event.button->button);
            if (index >= 0) io.AddMouseButtonEvent(index, event.button->state == In::ButtonState::Pressed);
            break;
        }
        case TimedEvent::Kind::Moved: {
            const ImVec2 at = place(event.vector);
            io.AddMousePosEvent(at.x, at.y);
            break;
        }
        case TimedEvent::Kind::Left: io.AddMousePosEvent(-FLT_MAX, -FLT_MAX); break;
        // input's wheel: x right and y up positive; Dear ImGui's: x left and y up positive (its SDL3 backend turns
        // SDL's x round the same way).
        case TimedEvent::Kind::Wheel: io.AddMouseWheelEvent(-event.vector.x, event.vector.y); break;
        case TimedEvent::Kind::Text: io.AddInputCharactersUTF8(event.text->c_str()); break;
        case TimedEvent::Kind::FocusLost: io.AddFocusEvent(false); break;
        case TimedEvent::Kind::Focus: io.AddFocusEvent(event.flag); break;
        }
    }
    ImGui::NewFrame();
    return {};
}

// ---- ImguiEnd

std::size_t ByteOffset(const std::string& text, const std::int32_t bytes) {
    if (bytes < 0) return text.size();
    return std::min(text.size(), static_cast<std::size_t>(bytes));
}

// The input method's composition at Dear ImGui's text cursor (Dear ImGui draws none; master's ImeComposition): the
// text on an opaque ground, underlined, the selected part thicker, the caret where the input method puts it. Display
// only: it follows input's TextInput and decides nothing.
void DrawComposition(const In::TextInput& text, const ImGuiPlatformImeData& ime) {
    if (text.composition.empty() || !ime.WantVisible) return;
    ImDrawList* list = ImGui::GetForegroundDrawList();
    ImFont* font = ImGui::GetFont();
    const float size = ime.InputLineHeight > 0.0F ? ime.InputLineHeight : ImGui::GetFontSize();
    // Dear ImGui reports one pixel left of its cursor (imgui_widgets.cpp).
    const ImVec2 origin{ime.InputPos.x + 1.0F, ime.InputPos.y};
    const std::string& s = text.composition;
    const auto widthTo = [&](const std::size_t offset) {
        return font->CalcTextSizeA(size, FLT_MAX, 0.0F, s.data(), s.data() + offset).x;
    };
    const float width = widthTo(s.size());
    const float bottom = origin.y + size;
    list->AddRectFilled(origin, {origin.x + width, bottom}, ImGui::GetColorU32(ImGuiCol_PopupBg));
    list->AddText(font, size, origin, ImGui::GetColorU32(ImGuiCol_Text), s.data(), s.data() + s.size());
    const ImU32 line = ImGui::GetColorU32(ImGuiCol_Text);
    list->AddLine({origin.x, bottom - 1.0F}, {origin.x + width, bottom - 1.0F}, line, 1.0F);
    if (text.cursorByte >= 0 && text.selectionBytes > 0) {
        const float from = widthTo(ByteOffset(s, text.cursorByte));
        const float to = widthTo(ByteOffset(s, text.cursorByte + text.selectionBytes));
        list->AddLine({origin.x + from, bottom - 1.0F}, {origin.x + to, bottom - 1.0F}, line, 3.0F);
    } else if (text.cursorByte >= 0) {
        const float at = origin.x + widthTo(ByteOffset(s, text.cursorByte));
        list->AddLine({at, origin.y}, {at, bottom - 1.0F}, ImGui::GetColorU32(ImGuiCol_InputTextCursor), 1.0F);
    }
}

// The textures' asks of this frame (Dear ImGui 1.92's ImTextureData, as its SDL_GPU backend handles them,
// imgui_impl_sdlgpu3.cpp:318-406): a new texture gets a key of its own as its id (SetTexID, then OK); an update copies
// the changed rectangle; a texture unused for a frame after Dear ImGui asked to destroy it is let go.
void CopyTextures(ImDrawData& data, ContextState& state, std::vector<Img::ImguiTextureOp>& out) {
    if (data.Textures == nullptr) return;
    for (ImTextureData* texture : *data.Textures) {
        if (texture->Status == ImTextureStatus_OK || texture->Status == ImTextureStatus_Destroyed) continue;
        if (texture->Status == ImTextureStatus_WantCreate) {
            Img::ImguiTextureOp op;
            op.kind = Img::ImguiTextureOp::Kind::Create;
            op.key = state.nextTexture++;
            op.width = static_cast<std::uint32_t>(texture->Width);
            op.height = static_cast<std::uint32_t>(texture->Height);
            const auto* pixels = static_cast<const std::uint8_t*>(texture->GetPixels());
            op.pixels.assign(pixels, pixels + texture->GetSizeInBytes());
            texture->SetTexID(static_cast<ImTextureID>(op.key));
            texture->SetStatus(ImTextureStatus_OK);
            out.push_back(std::move(op));
        } else if (texture->Status == ImTextureStatus_WantUpdates) {
            const ImTextureRect& rect = texture->UpdateRect;
            Img::ImguiTextureOp op;
            op.kind = Img::ImguiTextureOp::Kind::Update;
            op.key = static_cast<std::uint64_t>(texture->GetTexID());
            op.region = {rect.x, rect.y, rect.w, rect.h};
            const std::size_t row = static_cast<std::size_t>(rect.w) * static_cast<std::size_t>(texture->BytesPerPixel);
            op.pixels.resize(row * rect.h);
            for (int y = 0; y < rect.h; ++y) {
                std::memcpy(op.pixels.data() + row * static_cast<std::size_t>(y), texture->GetPixelsAt(rect.x, rect.y + y), row);
            }
            texture->SetStatus(ImTextureStatus_OK);
            if (rect.w > 0 && rect.h > 0) out.push_back(std::move(op));
        } else if (texture->Status == ImTextureStatus_WantDestroy && texture->UnusedFrames > 0) {
            Img::ImguiTextureOp op;
            op.kind = Img::ImguiTextureOp::Kind::Destroy;
            op.key = static_cast<std::uint64_t>(texture->GetTexID());
            texture->SetTexID(ImTextureID_Invalid);
            texture->SetStatus(ImTextureStatus_Destroyed);
            out.push_back(std::move(op));
        }
    }
}

// The draw lists one after another: vertices and indices as they are, each command's texture resolved to its id now
// (TexRef points into Dear ImGui, imgui.h:3875-3877), its clip rectangle as a rectangle.
void CopyDrawData(const ImDrawData& data, Img::ImguiFrame& frame) {
    for (const ImDrawList* list : data.CmdLists) {
        const auto vertexBase = static_cast<std::uint32_t>(frame.vertices.size());
        const auto indexBase = static_cast<std::uint32_t>(frame.indices.size());
        const auto* vertices = reinterpret_cast<const Engine::Render::Vertex2D*>(list->VtxBuffer.Data);
        frame.vertices.insert(frame.vertices.end(), vertices, vertices + list->VtxBuffer.Size);
        frame.indices.insert(frame.indices.end(), list->IdxBuffer.Data, list->IdxBuffer.Data + list->IdxBuffer.Size);
        for (const ImDrawCmd& command : list->CmdBuffer) {
            // No callback is run: render's commands are data (RD-1).
            if (command.UserCallback != nullptr || command.ElemCount == 0) continue;
            const ImVec4& c = command.ClipRect;
            const ImVec2 at = data.DisplayPos;
            Img::ImguiDraw draw;
            draw.texture = static_cast<std::uint64_t>(command.GetTexID());
            draw.clip = {c.x - at.x, c.y - at.y, c.z - c.x, c.w - c.y};
            draw.indexOffset = indexBase + command.IdxOffset;
            draw.indexCount = command.ElemCount;
            draw.vertexOffset = vertexBase + command.VtxOffset;
            frame.draws.push_back(draw);
        }
    }
}

Win::CursorIcon CursorOf(const ImGuiMouseCursor cursor) {
    switch (cursor) {
    case ImGuiMouseCursor_TextInput: return Win::CursorIcon::Text;
    case ImGuiMouseCursor_ResizeAll: return Win::CursorIcon::Move;
    case ImGuiMouseCursor_ResizeNS: return Win::CursorIcon::ResizeNs;
    case ImGuiMouseCursor_ResizeEW: return Win::CursorIcon::ResizeEw;
    case ImGuiMouseCursor_ResizeNESW: return Win::CursorIcon::ResizeNesw;
    case ImGuiMouseCursor_ResizeNWSE: return Win::CursorIcon::ResizeNwse;
    case ImGuiMouseCursor_Hand: return Win::CursorIcon::Pointer;
    case ImGuiMouseCursor_Wait: return Win::CursorIcon::Wait;
    case ImGuiMouseCursor_Progress: return Win::CursorIcon::Progress;
    case ImGuiMouseCursor_NotAllowed: return Win::CursorIcon::NotAllowed;
    default: return Win::CursorIcon::Default;
    }
}

// The input method's request from what Dear ImGui last told the platform: its text cursor, in logical pixels of the
// window.
In::TextInputRequest RequestOf(const ImGuiPlatformImeData& ime, const ImVec2 origin) {
    In::TextInputRequest request;
    request.enabled = ime.WantVisible || ime.WantTextInput;
    if (request.enabled) {
        request.areaPosition = {origin.x + ime.InputPos.x, origin.y + ime.InputPos.y};
        request.areaSize = {1.0F, ime.InputLineHeight};
    }
    return request;
}

SystemResult ImguiEnd(Kernel::ResMut<ImguiContext> owner, Kernel::Res<In::TextInput> text,
                      Kernel::ResMut<Img::ImguiFrame> frameMut, Kernel::ResMut<In::TextInputRequest> textInputRequest,
                      Kernel::ResMut<Win::WindowRequest> windowRequest, Kernel::MessageWriter<Win::CopyToClipboard> copies) {
    ImguiContext& imgui = owner.Get();
    ContextState& state = imgui.State();
    // ImguiBegin did not run this frame (its stage was skipped): there is no frame to end.
    if (!state.begun) return {};
    state.begun = false;
    ImGui::SetCurrentContext(imgui.Context());
    DrawComposition(*text, state.ime);
    ImGui::Render();
    ImDrawData& data = *ImGui::GetDrawData();

    Img::ImguiFrame& frame = frameMut.Get();
    frame = Img::ImguiFrame{};
    frame.context = state.id;
    frame.camera = state.camera;
    frame.displaySize = {data.DisplaySize.x, data.DisplaySize.y};
    CopyTextures(data, state, frame.textures);
    CopyDrawData(data, frame);

    // The input method: written only when Dear ImGui's wish changed, so another writer (world_ui) is not overwritten
    // every frame (IN-4).
    if (state.imeChanged) {
        textInputRequest.Get() = RequestOf(state.ime, state.viewportOrigin);
        state.imeChanged = false;
    }
    if ((ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NoMouseCursorChange) == 0) {
        windowRequest.Get().cursorIcon = CursorOf(ImGui::GetMouseCursor());
    }
    for (std::string& copy : state.copies) copies.Send(Win::CopyToClipboard{std::move(copy)});
    state.copies.clear();
    ImGui::SetCurrentContext(state.previous);
    state.previous = nullptr;
    return {};
}

Kernel::SystemOptions MountedAt(std::string name, const std::string& schedule, const std::string& stage,
                                std::vector<std::string> after) {
    Kernel::SystemOptions system;
    system.name = std::move(name);
    Kernel::Mount mount;
    mount.schedule = schedule;
    mount.stage = stage;
    mount.after = std::move(after);
    system.mounts.push_back(std::move(mount));
    return system;
}

} // namespace

void WorldImguiPlugin::Build(Engine::Orchestration::WorldSetup& setup) {
    const WorldImguiOptions options = OptionsOf(setup.Options<WorldImguiOptions>());
    Kernel::Registrar& r = setup.Registrar();
    // Dear ImGui's context is touched on the World's thread only.
    r.Resource<ImguiContext>({.name = "ImguiContext", .threadBound = true});
    r.Resource<ImguiCamera>({.name = "ImguiCamera"});
    r.Resource<Img::ImguiFrame>({.name = "ImguiFrame"});
    r.AddSystem<&ImguiBegin>(MountedAt(std::string(kImguiBegin), options.schedule, options.beginStage,
                                       {std::string(In::kInputSet)}));
    r.AddSystem<&ImguiEnd>(MountedAt(std::string(kImguiEnd), options.schedule, options.endStage, {}));
    setup.Prepare([options](Kernel::World& world) -> Engine::Base::Result<void, Engine::Orchestration::OrchestrationError> {
        world.SetResource(ImguiContext(options));
        if (world.Resource<ImguiCamera>() == nullptr) world.SetResource(ImguiCamera{});
        if (world.Resource<Img::ImguiFrame>() == nullptr) world.SetResource(Img::ImguiFrame{});
        return {};
    });
}

} // namespace GYO::Plugins::WorldImgui
