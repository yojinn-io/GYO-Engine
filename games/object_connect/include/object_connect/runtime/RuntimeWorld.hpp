#pragma once

#include "object_connect/game/MouseCursorPolicy.hpp"
#include "object_connect/input/PointerWrap.hpp"
#include "object_connect/math/Vec2.hpp"
#include "object_connect/runtime/GameData.hpp"
#include "object_connect/runtime/PlayfieldFit.hpp"
#include "object_connect/ui/MenuLayout.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/audio/Clip.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/text/FontData.hpp"
#include "engine/text/TextContext.hpp"
#include "engine/text/TextStyle.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The game with a window: what the original Game::Impl and InputSystem did
// around the game's own Systems (object_connect/world/ObjectConnectWorld.hpp),
// on the Engine's input, window and asset Modules.
//
//   generating   LoadGameData       requests the content, holds generation until
//                                   it is Complete, then fills the Catalog and
//                                   the text context (a failure ends the World)
//   Main/Update  ReadPlayerInput    input and window state -> FrameInput (the
//                                   original InputSystem::Sample, the UI hit test
//                                   and the page arrows); a wrap asks WarpCursor
//                (the game's Systems, after generation)
//                PresentMenus       the pages and the cursor as the frame ends (the
//                                   system cursor hidden where the game draws
//                                   its own); QuitChosen closes the window
//                PlaySounds         the sound (GameSound.hpp)
//   Main/Last    DrawFrame          the picture on render's 2D pass (Drawing.hpp)
//
// The window's settings (1280 x 720, not resizable) are the product's, in
// main.cpp. The World needs render_world (DrawFrame writes its Resources); a
// backend (sdl_gpu) draws them, and without one they are made and dropped.

namespace object_connect::runtime {

// The catalog ids of the content (assets/object_connect/asset_catalog.json).
inline constexpr std::string_view kLevelsId = "object_connect.levels";
inline constexpr std::string_view kNodesId = "object_connect.nodes";
inline constexpr std::string_view kUiFontId = "object_connect.font.ui";
inline constexpr std::array<std::string_view, 3> kCursorIds{
    "object_connect.cursor.normal", "object_connect.cursor.interactive", "object_connect.cursor.holding"};
// In SoundId order. Optional, as in the original: one that does not load is a
// warning and that sound stays silent.
enum class SoundId : std::uint8_t { Intro, Loop, Hold, Relax };
inline constexpr std::array<std::string_view, 4> kSoundIds{
    "object_connect.audio.bgm_start", "object_connect.audio.bgm_loop", "object_connect.audio.line_hold",
    "object_connect.audio.line_relax"};

// The content the game holds for its whole run, once generation has ended.
struct GameContent final {
    static constexpr bool kInSummary = false;
    GYO::Engine::Asset::Handle<LevelTable> levels;
    GYO::Engine::Asset::Handle<NodeTable> nodes;
    GYO::Engine::Asset::Handle<GYO::Engine::Text::FontData> uiFont;
    // In MouseCursorIcon order. Optional: an icon whose picture did not load is a warning, and the system's cursor
    // shows for it (cursorShown false).
    std::array<GYO::Engine::Asset::Handle<GYO::Engine::Image::ImageData>, kCursorIds.size()> cursors;
    std::array<bool, kCursorIds.size()> cursorShown{};
    // In SoundId order; a sound that did not load has an empty clip here.
    std::array<GYO::Engine::Asset::Handle<GYO::Engine::Audio::Clip>, 4> sounds;
    std::array<GYO::Engine::Audio::Clip, 4> clips;
    bool loaded = false;
};

// The fonts of the game's text, with the UI font in it once loaded.
struct UiText final {
    static constexpr bool kInSummary = false;
    GYO::Engine::Text::TextContext context;
    std::optional<GYO::Engine::Text::FontId> font;
};

// What ReadPlayerInput keeps from frame to frame (the original InputSystem's members).
struct PointerState final {
    static constexpr bool kInSummary = false;
    input::PointerWrap wrap;
    bool previousFocused = false;
    bool previousLeftHeld = false;
    // The last place the cursor had in the window (kept while it is outside).
    Vec2 lastClient{};
    bool focused = false;
    bool insideClient = false;
    // While a vessel is dragged on a wrapEdges level the cursor is locked (window's CursorGrab::Locked: hidden and
    // held by the OS) and the pointer is this place in the window, moved by the device's motion, so no screen edge
    // stops it; the original pushed through a stopped edge with DirectInput's relative motion.
    bool locked = false;
    Vec2 virtualClient{};
    // Where the playfield is in the window this frame (nullopt: the size is not known yet) and the pointer in the
    // playfield, for the picture.
    std::optional<PlayfieldFit> fit;
    Vec2 pointer{};
};

struct MenuPagesState final {
    static constexpr bool kInSummary = false;
    ui::MenuPages pages;
};

// The cursor the game shows this frame (the original MouseCursorRenderer's input).
struct CursorAppearance final {
    static constexpr bool kInSummary = false;
    MouseCursorIcon icon = MouseCursorIcon::Normal;
    // Focused and inside the window: the game's cursor replaces the system one (drawn by DrawFrame).
    bool custom = false;
};

// Registers the Resources and Systems above, and the game's own World
// (BuildWorld) with AfterGenerating() on its Systems.
void BuildRuntime(GYO::Engine::Orchestration::WorldSetup& setup);

// PresentMenus as an order target: the game's sounds play after the menus are shown.
struct PresentMenusSystem final {
    static constexpr std::string_view kName = "object_connect.PresentMenus";
};

} // namespace object_connect::runtime
