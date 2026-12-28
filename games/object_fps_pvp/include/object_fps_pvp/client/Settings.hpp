#pragma once

// The player's settings (game-flow declaration 3.6): the window's size (one of four fixed sizes; the picture keeps its
// shape inside it: the UI's fit, the cameras' own projection), how the window lies (a window, or borderless
// fullscreen), VSync, when the player wrote one, the name they sign in with (display-name declaration 4.1), whether
// the engine's performance overlay is shown (performance-overlay declaration 4.5), and how fast the mouse turns the view
// (mouse-sensitivity declaration 4.2), how its edges and its light are drawn, how loud it is and how the mouse turns the
// view up and down (settings-page declaration 4.5), and the developer mode with what its console shows (client/DeveloperConsole.hpp).
// One file per machine in the user's data directory, read when the program starts:
//
//   {"version": 1, "resolution": [1920, 1080], "windowMode": "windowed" | "borderless", "vsync": true,
//    "name": "...", "performanceOverlay": false, "mouseSensitivity": 1.0,
//    "mouseVerticalScale": 1.0, "mouseInvertY": false, "antiAliasing": 1 | 2 | 4, "brightness": 1.0, "masterVolume": 1.0,
//    "developerMode": false, "showHitShapes": false, "showInteractables": false}
//   (name and what follows it: optional; a number absent: 1, a switch absent: false; mouseSensitivity,
//    mouseVerticalScale and brightness: positive; masterVolume: 0 to 1)

#include "engine/base/Result.hpp"
#include "engine/io/IOError.hpp"
#include "engine/math/linear/VecInt.hpp"
#include "engine/window/Window.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

namespace object_fps_pvp::client {

// The sizes the settings offer (the user's: fixed, as many games have; a picture that does not fit the screen is the
// player's to change).
inline constexpr std::array<GYO::Engine::Math::Vec2i, 4> kResolutions = {
    GYO::Engine::Math::Vec2i{1280, 720}, GYO::Engine::Math::Vec2i{1600, 900}, GYO::Engine::Math::Vec2i{1920, 1080},
    GYO::Engine::Math::Vec2i{2560, 1440}};

// The samples of a pixel the settings offer (render's Msaa, whose values are the counts).
inline constexpr std::int32_t kAntiAliasingOff = 1;
inline constexpr std::array<std::int32_t, 3> kAntiAliasing = {kAntiAliasingOff, 2, 4};

// The window's mode is window's own (Windowed, BorderlessFullscreen); the file names them "windowed", "borderless".
// resolution is the window's size in physical pixels (what the screen shows; window's ResizeWindow and
// WindowSettings::size take logical ones: WindowSizeFor); in BorderlessFullscreen it is the size the window takes when
// it is a window again.
struct ClientSettings final {
    // The settings in force (a Resource of every Frame World, carried from screen to screen; ClientStart's first): not
    // in the World summary.
    static constexpr bool kInSummary = false;
    GYO::Engine::Math::Vec2i resolution = kResolutions[0];
    GYO::Engine::Window::WindowMode window = GYO::Engine::Window::WindowMode::Windowed;
    bool vsync = true;
    // The name the player chose; none: the machine's host name stands in (PlayerNameCandidate). An empty name is a
    // choice too: no name, so a display shows its fallback.
    std::optional<std::string> name{};
    // The engine's performance overlay, as the console was told (show_performance): shown only as ShowsPerformanceOverlay says.
    bool performanceOverlay = false;
    // The mouse's turn as a multiple of present's MouseRadiansPerCount (1: that rate). Any positive number: the range a
    // settings page offers is the page's.
    double mouseSensitivity = 1.0;
    // The turn up and down as a multiple of the turn to the sides (any positive number), and whether it is the other way.
    double mouseVerticalScale = 1.0;
    bool mouseInvertY = false;
    // Of the game's 3D picture (client/SettingsInForce.hpp): the samples of a pixel (one of kAntiAliasing), and its light
    // as a multiple of what the game draws (any positive number; 1: drawn as it is, without the passes that change it).
    std::int32_t antiAliasing = kAntiAliasingOff;
    double brightness = 1.0;
    // The gain of all the game's sounds, 0 to 1.
    double masterVolume = 1.0;
    // The developer mode: in a game, the key left of 1 opens the console (client/Console.hpp). What the console was told
    // to show is kept while the mode is off, and shown only while it is on (ShowsCheck).
    bool developerMode = false;
    bool showHitShapes = false;
    bool showInteractables = false;
    friend bool operator==(const ClientSettings&, const ClientSettings&) = default;
};

// Whether the performance overlay is shown: asked for, and in the developer mode. Only the console turns it off and only
// that mode opens the console, so one left on in the file must not stay on the screen without it.
[[nodiscard]] constexpr bool ShowsPerformanceOverlay(const ClientSettings& settings) noexcept {
    return settings.developerMode && settings.performanceOverlay;
}

inline constexpr std::uint32_t kSettingsVersion = 1;

[[nodiscard]] std::string EncodeSettings(const ClientSettings& settings);
// nullopt with error naming what was wrong (not JSON, another version, a size not offered, an unknown mode).
[[nodiscard]] std::optional<ClientSettings> DecodeSettings(const std::string& text, std::string& error);

// The settings in the file at path: the defaults when it is not there; when it cannot be read or is not a settings
// file, the defaults and problem says why (the program goes on with them).
struct LoadedSettings final {
    ClientSettings settings;
    std::string problem;
};
[[nodiscard]] LoadedSettings LoadSettings(const std::string& path);
[[nodiscard]] GYO::Engine::Base::Result<void, GYO::Engine::IO::IOError> SaveSettings(const std::string& path, const ClientSettings& settings);

// The most bytes of the name a Client sends: the sign-in request stays well inside the services' body limit (4096
// bytes) whatever a settings file says; the identity service keeps 32 code points of it (display-name declaration 4.1).
// A longer one is cut at a UTF-8 boundary.
inline constexpr std::size_t kNameCandidateBytes = 256;

// The name this player signs in with (display-name declaration 4.1): the settings' name when there is one (empty
// included: the player chose none); otherwise the first label of the machine's host name ("kuro-mac" of
// "kuro-mac.local" or "kuro-mac.example.com"), asked of hostName only then (nullopt: not known, no name).
[[nodiscard]] std::string PlayerNameCandidate(const ClientSettings& settings,
                                              const std::function<std::optional<std::string>()>& hostName);

// The window's size in logical pixels that shows physical pixels at a scale factor (window's WindowState::scaleFactor;
// one that is not positive counts as 1).
[[nodiscard]] GYO::Engine::Math::Vec2i WindowSizeFor(GYO::Engine::Math::Vec2i physical, float scale);

// The size offered after this one (direction 1) or before it (-1), round; and the player's words for a size.
[[nodiscard]] GYO::Engine::Math::Vec2i NextResolution(GYO::Engine::Math::Vec2i now, int direction = 1);
// The same for kAntiAliasing.
[[nodiscard]] std::int32_t NextAntiAliasing(std::int32_t now, int direction);
[[nodiscard]] std::string ResolutionText(GYO::Engine::Math::Vec2i size);

} // namespace object_fps_pvp::client
