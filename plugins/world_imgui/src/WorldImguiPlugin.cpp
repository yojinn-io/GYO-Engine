#include "plugins/world_imgui/WorldImguiPlugin.hpp"

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <span>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "engine/base/Result.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/input/Input.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/os/Files.hpp"
#include "engine/window/Window.hpp"
#include "engine/window/WindowModule.hpp"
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

// Dear ImGui's file of its windows' places, in the settings directory.
constexpr const char* kSettingsFileName = "imgui.ini";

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
    // What Dear ImGui last told the platform about the input method, and the request ImguiEnd last wrote from it
    // (none yet: input's default, off).
    ImGuiPlatformImeData ime{};
    In::TextInputRequest written{};
    // The cursor ImguiEnd last wrote; nullopt: none yet.
    std::optional<ImGuiMouseCursor> cursor;
    // The chosen camera of this frame and its viewport's top-left corner, in logical pixels of the window.
    std::optional<std::uint64_t> camera;
    ImVec2 viewportOrigin{0.0F, 0.0F};
    // Dear ImGui keeps a pointer to the file name.
    std::string settingsFile;
};

// Dear ImGui's callbacks: each reaches the state through the context it is called for (imgui_internal.h's
// GetPlatformIO(ctx)).
const char* GetClipboard(ImGuiContext* context) {
    const auto* state = static_cast<const ContextState*>(ImGui::GetPlatformIO(context).Platform_ClipboardUserData);
    return state->clipboard.c_str();
}

void SetClipboard(ImGuiContext* context, const char* text) {
    auto* state = static_cast<ContextState*>(ImGui::GetPlatformIO(context).Platform_ClipboardUserData);
    state->copies.emplace_back(text != nullptr ? text : "");
}

void SetImeData(ImGuiContext* context, ImGuiViewport*, ImGuiPlatformImeData* data) {
    auto* state = static_cast<ContextState*>(ImGui::GetPlatformIO(context).Platform_ImeUserData);
    state->ime = *data;
}

std::uint64_t NextContextId() {
    static std::atomic<std::uint64_t> next{1};
    return next.fetch_add(1);
}

// world_imgui's Resource: this World's Dear ImGui context, destroyed with it.
class ImguiContextOwner final {
public:
    static constexpr bool kInSummary = false;

    explicit ImguiContextOwner(const WorldImguiOptions& options) : state_(std::make_unique<ContextState>()) {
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
        AddFont(*io.Fonts, options);
        ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
        platform.Platform_ClipboardUserData = state_.get();
        platform.Platform_GetClipboardTextFn = &GetClipboard;
        platform.Platform_SetClipboardTextFn = &SetClipboard;
        platform.Platform_ImeUserData = state_.get();
        platform.Platform_SetImeDataFn = &SetImeData;
        ImGui::SetCurrentContext(previous);
    }
    ImguiContextOwner(ImguiContextOwner&& other) noexcept
        : context_(std::exchange(other.context_, nullptr)), state_(std::move(other.state_)) {}
    ImguiContextOwner& operator=(ImguiContextOwner&& other) noexcept {
        if (this != &other) {
            Destroy();
            context_ = std::exchange(other.context_, nullptr);
            state_ = std::move(other.state_);
        }
        return *this;
    }
    ImguiContextOwner(const ImguiContextOwner&) = delete;
    ImguiContextOwner& operator=(const ImguiContextOwner&) = delete;
    ~ImguiContextOwner() { Destroy(); }

    [[nodiscard]] ImGuiContext* Context() const noexcept { return context_; }
    [[nodiscard]] ContextState& State() const noexcept { return *state_; }

    // Where Dear ImGui keeps its windows' places; empty: nowhere (section 4.2, point 10).
    static std::string SettingsFile(const WorldImguiOptions& options) {
        if (options.settingsDirectory) {
            return options.settingsDirectory->empty() ? std::string()
                                                      : *options.settingsDirectory + "/" + kSettingsFileName;
        }
        if (options.settingsApplication.empty()) return {};
        auto directory = Engine::OS::Files::UserDataDirectory(options.settingsOrganization, options.settingsApplication);
        if (!directory) return {};
        return *directory + "/" + kSettingsFileName;
    }

    // The font of the options at their size, then their fallback fonts merged into it in order; no bytes: Dear
    // ImGui's own (Latin only), the fallback fonts merged all the same. Bytes that are not a font are the author's
    // mistake: Dear ImGui's assertion (IM_ASSERT, GYO_ASSERT) stops there.
    static void AddFont(ImFontAtlas& atlas, const WorldImguiOptions& options) {
        if (options.font.empty()) {
            ImFontConfig config;
            config.SizePixels = options.fontSize;
            atlas.AddFontDefault(&config);
        } else {
            Img::AddFontFromBytes(atlas, options.font, options.fontSize);
        }
        for (const std::span<const std::byte> fallback : options.fallbackFonts) {
            Img::MergeFontFromBytes(atlas, fallback, options.fontSize);
        }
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

// ---- ImguiBegin

ImGuiKey LetterOrDigit(const char32_t character) {
    if (character >= U'a' && character <= U'z') return static_cast<ImGuiKey>(ImGuiKey_A + (character - U'a'));
    if (character >= U'A' && character <= U'Z') return static_cast<ImGuiKey>(ImGuiKey_A + (character - U'A'));
    if (character >= U'0' && character <= U'9') return static_cast<ImGuiKey>(ImGuiKey_0 + (character - U'0'));
    return ImGuiKey_None;
}

// ByPlace maps these runs of input's KeyCode onto Dear ImGui's by offset: both sides run without gaps.
template <auto First, auto Last, ImGuiKey ImFirst, ImGuiKey ImLast>
constexpr bool kSameRun = static_cast<int>(Last) - static_cast<int>(First) == static_cast<int>(ImLast) - static_cast<int>(ImFirst);
static_assert(kSameRun<In::KeyCode::A, In::KeyCode::Z, ImGuiKey_A, ImGuiKey_Z>);
static_assert(kSameRun<In::KeyCode::Digit1, In::KeyCode::Digit9, ImGuiKey_1, ImGuiKey_9>);
static_assert(kSameRun<In::KeyCode::F1, In::KeyCode::F12, ImGuiKey_F1, ImGuiKey_F12>);
static_assert(kSameRun<In::KeyCode::F13, In::KeyCode::F24, ImGuiKey_F13, ImGuiKey_F24>);
static_assert(kSameRun<In::KeyCode::Numpad1, In::KeyCode::Numpad9, ImGuiKey_Keypad1, ImGuiKey_Keypad9>);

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

constexpr int kImguiButtonBack = 3;
constexpr int kImguiButtonForward = 4;

int ButtonOf(const In::MouseButton button) {
    switch (button) {
    case In::MouseButton::Left: return ImGuiMouseButton_Left;
    case In::MouseButton::Right: return ImGuiMouseButton_Right;
    case In::MouseButton::Middle: return ImGuiMouseButton_Middle;
    // Dear ImGui's extra buttons, as its SDL3 backend numbers them (X1, X2).
    case In::MouseButton::Back: return kImguiButtonBack;
    case In::MouseButton::Forward: return kImguiButtonForward;
    }
    return -1;
}

void Modifiers(ImGuiIO& io, const In::KeyModifiers modifiers) {
    io.AddKeyEvent(ImGuiMod_Ctrl, modifiers.Has(In::KeyModifier::Control));
    io.AddKeyEvent(ImGuiMod_Shift, modifiers.Has(In::KeyModifier::Shift));
    io.AddKeyEvent(ImGuiMod_Alt, modifiers.Has(In::KeyModifier::Alt));
    io.AddKeyEvent(ImGuiMod_Super, modifiers.Has(In::KeyModifier::Super));
}

// One input event of the frame, as Dear ImGui takes it; the frame's events are fed in the order they happened (input's
// Message types are read apart, IN-1).
struct FocusChanged final {
    bool focused = false;
};
using InputEvent = std::variant<const In::KeyboardInput*, const In::MouseButtonInput*, const In::CursorMoved*,
                                const In::CursorLeft*, const In::MouseWheel*, const In::TextCommitted*, FocusChanged>;
struct TimedEvent final {
    Engine::Time::TimePoint time{};
    InputEvent event;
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

// Dear ImGui's display this frame: the camera's viewport in logical pixels; with no camera, the window (nothing is
// drawn).
void SetDisplay(ImGuiIO& io, ContextState& state, const std::optional<ChosenCamera>& camera, const Win::WindowState& window) {
    if (camera) {
        const float scale = camera->computed->scaleFactor > 0.0F ? camera->computed->scaleFactor : 1.0F;
        const Cam::Viewport& viewport = camera->computed->viewport;
        state.camera = camera->entity;
        state.viewportOrigin = {static_cast<float>(viewport.position.x) / scale, static_cast<float>(viewport.position.y) / scale};
        io.DisplaySize = {static_cast<float>(viewport.size.x) / scale, static_cast<float>(viewport.size.y) / scale};
        io.DisplayFramebufferScale = {scale, scale};
        return;
    }
    state.camera.reset();
    state.viewportOrigin = {0.0F, 0.0F};
    const Engine::Math::Vec2 size = window.known ? window.LogicalSize() : Engine::Math::Vec2{};
    const float scale = window.known && window.scaleFactor > 0.0F ? window.scaleFactor : 1.0F;
    io.DisplaySize = {size.x, size.y};
    io.DisplayFramebufferScale = {scale, scale};
}

// The frame's input Messages, in the order they happened.
template <class... Readers>
std::vector<TimedEvent> GatherEvents(Kernel::MessageReader<In::KeyboardFocusLost>& focusLost,
                                     Kernel::MessageReader<In::InputEventsDropped>& dropped,
                                     Kernel::MessageReader<Win::WindowFocused>& focused, Readers&... readers) {
    std::vector<TimedEvent> events;
    (
        [&] {
            for (const auto* message : readers.Read()) events.push_back({message->time, message});
        }(),
        ...);
    for (const In::KeyboardFocusLost* f : focusLost.Read()) events.push_back({f->time, FocusChanged{false}});
    // Events were dropped: what was held is unknown, as after a focus loss (IN-3; Dear ImGui lets go of every key and
    // button on a focus loss).
    for (const In::InputEventsDropped* d : dropped.Read()) events.push_back({d->time, FocusChanged{false}});
    for (const Win::WindowFocused* f : focused.Read()) events.push_back({f->time, FocusChanged{f->focused}});
    std::stable_sort(events.begin(), events.end(),
                     [](const TimedEvent& a, const TimedEvent& b) { return a.time < b.time; });
    return events;
}

// Feeds the events to Dear ImGui; places are made relative to the viewport's corner.
void FeedEvents(ImGuiIO& io, const std::vector<TimedEvent>& events, const ImVec2 origin) {
    const auto place = [origin](const Engine::Math::Vec2 p) { return ImVec2{p.x - origin.x, p.y - origin.y}; };
    for (const TimedEvent& timed : events) {
        std::visit(
            [&](const auto& event) {
                using E = std::decay_t<decltype(event)>;
                if constexpr (std::is_same_v<E, const In::KeyboardInput*>) {
                    Modifiers(io, event->modifiers);
                    const ImGuiKey key = KeyOf(*event);
                    if (key != ImGuiKey_None) io.AddKeyEvent(key, event->state == In::ButtonState::Pressed);
                } else if constexpr (std::is_same_v<E, const In::MouseButtonInput*>) {
                    const ImVec2 at = place(event->position);
                    io.AddMousePosEvent(at.x, at.y);
                    const int index = ButtonOf(event->button);
                    if (index >= 0) io.AddMouseButtonEvent(index, event->state == In::ButtonState::Pressed);
                } else if constexpr (std::is_same_v<E, const In::CursorMoved*>) {
                    const ImVec2 at = place(event->position);
                    io.AddMousePosEvent(at.x, at.y);
                } else if constexpr (std::is_same_v<E, const In::CursorLeft*>) {
                    io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
                } else if constexpr (std::is_same_v<E, const In::MouseWheel*>) {
                    // input's wheel: x right and y up positive; Dear ImGui's: x left and y up positive (its SDL3
                    // backend turns SDL's x round the same way).
                    io.AddMouseWheelEvent(-event->delta.x, event->delta.y);
                } else if constexpr (std::is_same_v<E, const In::TextCommitted*>) {
                    io.AddInputCharactersUTF8(event->text.c_str());
                } else {
                    io.AddFocusEvent(event.focused);
                }
            },
            timed.event);
    }
}

// Dear ImGui's step: real time, so the UI keeps moving while the game's time is paused. It needs a positive step; the
// first frame has none (its backends take 1/60 then).
float StepOf(const Engine::WorldTime::RealTime& time) {
    constexpr double kSecondsPerNanosecond = 1e-9;
    constexpr float kFirstStep = 1.0F / 60.0F;
    return time.delta > 0 ? static_cast<float>(static_cast<double>(time.delta) * kSecondsPerNanosecond) : kFirstStep;
}

SystemResult ImguiBegin(Kernel::MessageReader<In::KeyboardInput> keys, Kernel::MessageReader<In::MouseButtonInput> buttons,
                        Kernel::MessageReader<In::CursorMoved> moved, Kernel::MessageReader<In::CursorLeft> left,
                        Kernel::MessageReader<In::MouseWheel> wheels, Kernel::MessageReader<In::TextCommitted> commits,
                        Kernel::MessageReader<In::KeyboardFocusLost> focusLost,
                        Kernel::MessageReader<In::InputEventsDropped> dropped,
                        Kernel::MessageReader<Win::WindowFocused> focused, Kernel::Res<Win::WindowState> window,
                        Kernel::Res<Win::Clipboard> clipboard, Kernel::Res<Engine::WorldTime::RealTime> time,
                        Kernel::Res<ImguiCamera> wanted, CameraQuery cameras, TargetQuery targets,
                        Kernel::ResMut<ImguiContextOwner> owner) {
    ImguiContextOwner& imgui = owner.Get();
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
    SetDisplay(io, state, CameraOf(*wanted, cameras, targets), *window);
    io.DeltaTime = StepOf(*time);
    state.clipboard = clipboard->text;
    FeedEvents(io, GatherEvents(focusLost, dropped, focused, keys, buttons, moved, left, wheels, commits),
               state.viewportOrigin);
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
    // Dear ImGui reports one pixel left of its cursor (imgui_widgets.cpp).
    constexpr float kCursorOffset = 1.0F;
    // The underline sits one pixel above the line's bottom; the selected part is thicker.
    constexpr float kUnderlineRise = 1.0F;
    constexpr float kUnderline = 1.0F;
    constexpr float kSelectedUnderline = 3.0F;
    constexpr float kCaret = 1.0F;
    if (text.composition.empty() || !ime.WantVisible) return;
    ImDrawList* list = ImGui::GetForegroundDrawList();
    ImFont* font = ImGui::GetFont();
    const float size = ime.InputLineHeight > 0.0F ? ime.InputLineHeight : ImGui::GetFontSize();
    const ImVec2 origin{ime.InputPos.x + kCursorOffset, ime.InputPos.y};
    const std::string& s = text.composition;
    const auto widthTo = [&](const std::size_t offset) {
        return font->CalcTextSizeA(size, FLT_MAX, 0.0F, s.data(), s.data() + offset).x;
    };
    const float width = widthTo(s.size());
    const float bottom = origin.y + size;
    list->AddRectFilled(origin, {origin.x + width, bottom}, ImGui::GetColorU32(ImGuiCol_PopupBg));
    list->AddText(font, size, origin, ImGui::GetColorU32(ImGuiCol_Text), s.data(), s.data() + s.size());
    const ImU32 line = ImGui::GetColorU32(ImGuiCol_Text);
    const float underline = bottom - kUnderlineRise;
    list->AddLine({origin.x, underline}, {origin.x + width, underline}, line, kUnderline);
    if (text.cursorByte >= 0 && text.selectionBytes > 0) {
        const float from = widthTo(ByteOffset(s, text.cursorByte));
        const float to = widthTo(ByteOffset(s, text.cursorByte + text.selectionBytes));
        list->AddLine({origin.x + from, underline}, {origin.x + to, underline}, line, kSelectedUnderline);
    } else if (text.cursorByte >= 0) {
        const float at = origin.x + widthTo(ByteOffset(s, text.cursorByte));
        list->AddLine({at, origin.y}, {at, underline}, ImGui::GetColorU32(ImGuiCol_InputTextCursor), kCaret);
    }
}

Img::ImguiTexture* FindTexture(Img::ImguiTextureSet& set, const std::uint64_t key) {
    const auto found = std::find_if(set.textures.begin(), set.textures.end(),
                                    [key](const Img::ImguiTexture& texture) { return texture.key == key; });
    return found == set.textures.end() ? nullptr : &*found;
}

// Takes what Dear ImGui asks of its textures this frame (1.92's ImTextureData, as its SDL_GPU backend handles them,
// imgui_impl_sdlgpu3.cpp:318-406) into the set: a new texture gets a key of its own as its id (SetTexID, then OK) and
// its whole content; an update copies the changed rectangle into the content and is one more revision; a texture
// unused for a frame after Dear ImGui asked to destroy it leaves the set. Dear ImGui's ask is answered once the set
// holds it: the render side converges to the set (ImguiFrame.hpp).
void TakeTextureRequests(ImDrawData& data, ContextState& state, Img::ImguiTextureSet& set) {
    if (data.Textures == nullptr) return;
    for (ImTextureData* texture : *data.Textures) {
        if (texture->Status == ImTextureStatus_OK || texture->Status == ImTextureStatus_Destroyed) continue;
        // render's RenderTextures take RGBA8 only; Dear ImGui makes RGBA32 unless a tool asks for Alpha8.
        GYO_ASSERT(texture->Format == ImTextureFormat_RGBA32);
        if (texture->Status == ImTextureStatus_WantCreate) {
            Img::ImguiTexture made;
            made.key = state.nextTexture++;
            made.width = static_cast<std::uint32_t>(texture->Width);
            made.height = static_cast<std::uint32_t>(texture->Height);
            made.revision = 1;
            const auto* pixels = static_cast<const std::uint8_t*>(texture->GetPixels());
            made.pixels.assign(pixels, pixels + texture->GetSizeInBytes());
            texture->SetTexID(static_cast<ImTextureID>(made.key));
            texture->SetStatus(ImTextureStatus_OK);
            set.textures.push_back(std::move(made));
        } else if (texture->Status == ImTextureStatus_WantUpdates) {
            Img::ImguiTexture* kept = FindTexture(set, static_cast<std::uint64_t>(texture->GetTexID()));
            GYO_ASSERT(kept != nullptr);
            const ImTextureRect& rect = texture->UpdateRect;
            if (rect.w > 0 && rect.h > 0) {
                const std::size_t row = static_cast<std::size_t>(rect.w) * static_cast<std::size_t>(texture->BytesPerPixel);
                const std::size_t pitch = static_cast<std::size_t>(texture->Width) * static_cast<std::size_t>(texture->BytesPerPixel);
                for (int y = 0; y < rect.h; ++y) {
                    const std::size_t at = static_cast<std::size_t>(rect.y + y) * pitch +
                                           static_cast<std::size_t>(rect.x) * static_cast<std::size_t>(texture->BytesPerPixel);
                    std::memcpy(kept->pixels.data() + at, texture->GetPixelsAt(rect.x, rect.y + y), row);
                }
                ++kept->revision;
                kept->changes.push_back({kept->revision, {rect.x, rect.y, rect.w, rect.h}});
                if (kept->changes.size() > Img::kImguiChangesKept) kept->changes.erase(kept->changes.begin());
            }
            texture->SetStatus(ImTextureStatus_OK);
        } else if (texture->Status == ImTextureStatus_WantDestroy && texture->UnusedFrames > 0) {
            const auto key = static_cast<std::uint64_t>(texture->GetTexID());
            std::erase_if(set.textures, [key](const Img::ImguiTexture& kept) { return kept.key == key; });
            texture->SetTexID(ImTextureID_Invalid);
            texture->SetStatus(ImTextureStatus_Destroyed);
        }
    }
}

// The frame data copies Dear ImGui's buffers as they are: its vertex is render's Vertex2D byte for byte (position,
// uv, colour; IM_COL32 packs R in the lowest byte, so the bytes in memory are R, G, B, A on the little-endian
// platforms GYO builds for), its index is 32 bits (ImguiConfig.hpp) and its texture id is 64 bits.
static_assert(sizeof(ImDrawVert) == sizeof(Engine::Render::Vertex2D));
static_assert(offsetof(ImDrawVert, pos) == offsetof(Engine::Render::Vertex2D, position));
static_assert(offsetof(ImDrawVert, uv) == offsetof(Engine::Render::Vertex2D, uv));
static_assert(offsetof(ImDrawVert, col) == offsetof(Engine::Render::Vertex2D, color));
static_assert(std::is_trivially_copyable_v<ImDrawVert> && std::is_trivially_copyable_v<Engine::Render::Vertex2D>);
static_assert(sizeof(ImDrawIdx) == sizeof(std::uint32_t) && std::is_unsigned_v<ImDrawIdx>);
static_assert(sizeof(ImTextureID) == sizeof(std::uint64_t));
static_assert(ImTextureID_Invalid == 0);

// The draw lists one after another: vertices and indices as they are, each command's texture resolved to its id now
// (TexRef points into Dear ImGui, imgui.h:3875-3877), its clip rectangle as a rectangle.
void CopyDrawData(const ImDrawData& data, Img::ImguiFrame& frame) {
    for (const ImDrawList* list : data.CmdLists) {
        const auto vertexBase = static_cast<std::uint32_t>(frame.vertices.size());
        const auto indexBase = static_cast<std::uint32_t>(frame.indices.size());
        frame.vertices.resize(frame.vertices.size() + static_cast<std::size_t>(list->VtxBuffer.Size));
        // Trivially copyable (asserted above); through void* since Vertex2D's members have defaults.
        std::memcpy(static_cast<void*>(frame.vertices.data() + vertexBase), list->VtxBuffer.Data,
                    static_cast<std::size_t>(list->VtxBuffer.Size) * sizeof(ImDrawVert));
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
    // The area is the caret: a line, one pixel wide.
    constexpr float kCaretWidth = 1.0F;
    In::TextInputRequest request;
    request.enabled = ime.WantVisible || ime.WantTextInput;
    if (request.enabled) {
        request.areaPosition = {origin.x + ime.InputPos.x, origin.y + ime.InputPos.y};
        request.areaSize = {kCaretWidth, ime.InputLineHeight};
    }
    return request;
}

// window's cursor from Dear ImGui's, written only when Dear ImGui's changed (another writer, world_ui, is not
// overwritten every frame): its shape, or hidden for ImGuiMouseCursor_None (as its SDL3 backend hides it).
void WriteCursor(ContextState& state, Win::WindowRequest& request) {
    if ((ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NoMouseCursorChange) != 0) return;
    const ImGuiMouseCursor cursor = ImGui::GetMouseCursor();
    if (state.cursor == cursor) return;
    state.cursor = cursor;
    request.cursorVisible = cursor != ImGuiMouseCursor_None;
    if (request.cursorVisible) request.cursorIcon = CursorOf(cursor);
}

SystemResult ImguiEnd(Kernel::ResMut<ImguiContextOwner> owner, Kernel::Res<In::TextInput> text,
                      Kernel::ResMut<Img::ImguiFrame> frameMut, Kernel::ResMut<Img::ImguiTextureSet> textures,
                      Kernel::ResMut<In::TextInputRequest> textInputRequest,
                      Kernel::ResMut<Win::WindowRequest> windowRequest, Kernel::MessageWriter<Win::CopyToClipboard> copies) {
    ImguiContextOwner& imgui = owner.Get();
    ContextState& state = imgui.State();
    // ImguiBegin did not run this frame (its stage was skipped): there is no frame to end.
    if (!state.begun) return {};
    state.begun = false;
    ImGui::SetCurrentContext(imgui.Context());
    DrawComposition(*text, state.ime);
    ImGui::Render();
    ImDrawData& data = *ImGui::GetDrawData();

    Img::ImguiFrame& frame = frameMut.Get();
    frame.camera = state.camera;
    frame.displaySize = {data.DisplaySize.x, data.DisplaySize.y};
    frame.vertices.clear();
    frame.indices.clear();
    frame.draws.clear();
    // The textures first: a draw resolves its texture's id, which a new texture gets here.
    textures.Get().context = state.id;
    TakeTextureRequests(data, state, textures.Get());
    CopyDrawData(data, frame);

    // The input method: written only when the request from Dear ImGui's wish changed, so another writer (world_ui) is
    // not overwritten every frame (IN-4).
    const In::TextInputRequest request = RequestOf(state.ime, state.viewportOrigin);
    if (request != state.written) {
        textInputRequest.Get() = request;
        state.written = request;
    }
    WriteCursor(state, windowRequest.Get());
    for (std::string& copy : state.copies) copies.Send(Win::CopyToClipboard{std::move(copy)});
    state.copies.clear();
    ImGui::SetCurrentContext(state.previous);
    state.previous = nullptr;
    return {};
}

Kernel::SystemOptions MountedAt(std::string name, const std::string& schedule, const std::string& stage,
                                std::vector<Kernel::OrderTarget> after) {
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

std::vector<std::span<const std::byte>> EngineFallbackFonts() {
    const std::span<const Engine::DefaultFonts::EmbeddedFont> fonts = Engine::DefaultFonts::Fonts();
    std::vector<std::span<const std::byte>> bytes;
    for (const Engine::DefaultFonts::EmbeddedFont& font : fonts.subspan(1)) bytes.push_back(font.bytes);
    return bytes;
}

void WorldImguiPlugin::Build(Engine::Orchestration::WorldSetup& setup) {
    const WorldImguiOptions options = OptionsOf(setup.Options<WorldImguiOptions>());
    Kernel::Registrar& r = setup.Registrar();
    // Dear ImGui's context is touched on the World's thread only.
    r.Resource<ImguiContextOwner>({.name = "ImguiContextOwner", .threadBound = true});
    r.Resource<ImguiCamera>({.name = "ImguiCamera"});
    r.Resource<Img::ImguiFrame>({.name = "ImguiFrame"});
    r.Resource<Img::ImguiTextureSet>({.name = "ImguiTextureSet"});
    // After input's and window's sets: this frame's input, focus, clipboard and window are in.
    r.AddSystem<&ImguiBegin>(MountedAt(std::string(ImguiBeginSystem::kName), options.schedule, options.beginStage,
                                       {In::InputSet{}, Win::WindowSet{}}));
    r.AddSystem<&ImguiEnd>(MountedAt(std::string(ImguiEndSystem::kName), options.schedule, options.endStage, {}));
    setup.Prepare([options](Kernel::World& world) -> Engine::Base::Result<void, Engine::Orchestration::OrchestrationError> {
        world.SetResource(ImguiContextOwner(options));
        if (world.Resource<ImguiCamera>() == nullptr) world.SetResource(ImguiCamera{});
        if (world.Resource<Img::ImguiFrame>() == nullptr) world.SetResource(Img::ImguiFrame{});
        if (world.Resource<Img::ImguiTextureSet>() == nullptr) world.SetResource(Img::ImguiTextureSet{});
        return {};
    });
}

} // namespace GYO::Plugins::WorldImgui
