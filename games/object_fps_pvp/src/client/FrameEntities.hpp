#pragma once

// The game screen's own entities in its Frame World and the layers its cameras draw: fixed ids outside both allotter
// ranges (world::kMatchIds, world::kClientIds; above kFrameIds), put in by the prepare functions before the first step.
// The stand-in bodies come from the Client's allotter. A menu-like screen's are ScreenBuilds.hpp's.

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec2.hpp"

#include <cstdint>

namespace object_fps_pvp::client {

// ---- Entities.
inline constexpr GYO::Kernel::EntityId kCamera = 3'000'010;           // the world camera, at the own player's eye
inline constexpr GYO::Kernel::EntityId kHudCamera = 3'000'011;        // the 2D camera of the HUD and the pages
inline constexpr GYO::Kernel::EntityId kFlash = 3'000'014;
inline constexpr GYO::Kernel::EntityId kViewCamera = 3'000'018;       // the first-person weapon's camera, at the eye
inline constexpr GYO::Kernel::EntityId kHitDirection = 3'000'019;
inline constexpr GYO::Kernel::EntityId kOverlay = 3'000'020;          // the pages' UI root (GamePage)
inline constexpr GYO::Kernel::EntityId kHitMarker = 3'000'021;
inline constexpr GYO::Kernel::EntityId kCutsceneCamera = 3'000'023;   // the departure's cutscene's camera (off until it plays)
inline constexpr GYO::Kernel::EntityId kCutscenePlayer = 3'000'024;   // ... its timeline's player
inline constexpr GYO::Kernel::EntityId kHoldRing = 3'000'029;         // the hold's or the reload's progress, around the crosshair
inline constexpr GYO::Kernel::EntityId kRoundFigureCamera = 3'000'041; // the round's page's camera, before the figure (off but on that page)
inline constexpr GYO::Kernel::EntityId kHud = 3'000'042;              // the HUD's document (HudView.hpp), under the pages
inline constexpr GYO::Kernel::EntityId kOutlines = 3'000'035;         // the developer console's outlines (DeveloperConsole.hpp)
inline constexpr GYO::Kernel::EntityId kCutsceneSurround = 3'000'040; // the colour around the cutscene's letterboxed picture (on with it)
inline constexpr GYO::Kernel::EntityId kSkyBox = 3'000'043;           // what a sky that changes with the round is drawn on (SkyCourseView.hpp)
inline constexpr GYO::Kernel::EntityId kShow = 3'000'044;             // the sky's show: its timeline's player and its values (ShowView.hpp)

// ---- The least the HUD camera sees, in its units: the canvas of the HUD's document, as its layout fits it (FitHudCamera).
inline constexpr GYO::Engine::Math::Vec2 kHudCanvas{1920.0F, 1080.0F};

// ---- Layers (RenderLayers bits).
inline constexpr std::uint32_t kWorldLayer = 0;        // the world: the world camera's, and the cutscene's
inline constexpr std::uint32_t kViewLayer = 1;         // the first-person weapon: the viewmodel camera's only (render page 8.1)
inline constexpr std::uint32_t kHudLayer = 2;          // the HUD's shapes: the HUD camera's
inline constexpr std::uint32_t kNameLayer = 3;         // the labels over the heads: the HUD camera's too, while they show (HudShown)
inline constexpr std::uint32_t kRoundFigureLayer = 4;  // the figure of the round's page: that page's camera's only
inline constexpr std::uint32_t kPortalLayer = 5;       // what is seen in a doorway, as the world camera sees it: that camera's only

} // namespace object_fps_pvp::client
