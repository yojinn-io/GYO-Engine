#pragma once

// The game screen's own entities in its Frame World and the layers its cameras draw: fixed ids outside both allotter
// ranges (world::kMatchIds, world::kClientIds; above kFrameIds), put in by the prepare functions before the first step.
// The stand-in bodies come from the Client's allotter. A menu-like screen's are ScreenBuilds.hpp's.

#include "engine/kernel/Kernel.hpp"

#include <array>
#include <cstdint>

namespace object_fps_pvp::client {

// ---- Entities.
inline constexpr GYO::Kernel::EntityId kCamera = 3'000'010;           // the world camera, at the own player's eye
inline constexpr GYO::Kernel::EntityId kHudCamera = 3'000'011;        // the 2D camera of the HUD and the pages
inline constexpr GYO::Kernel::EntityId kCrosshair = 3'000'013;
inline constexpr GYO::Kernel::EntityId kFlash = 3'000'014;
inline constexpr GYO::Kernel::EntityId kHpText = 3'000'015;
inline constexpr GYO::Kernel::EntityId kAmmoText = 3'000'016;
inline constexpr GYO::Kernel::EntityId kStatusText = 3'000'017;
inline constexpr GYO::Kernel::EntityId kViewCamera = 3'000'018;       // the first-person weapon's camera, at the eye
inline constexpr GYO::Kernel::EntityId kHitDirection = 3'000'019;
inline constexpr GYO::Kernel::EntityId kOverlay = 3'000'020;          // the pages' UI root (GamePage)
inline constexpr GYO::Kernel::EntityId kHitMarker = 3'000'021;
inline constexpr GYO::Kernel::EntityId kCardAction = 3'000'022;       // the focus card's action line
inline constexpr GYO::Kernel::EntityId kCutsceneCamera = 3'000'023;   // the departure's cutscene's camera (off until it plays)
inline constexpr GYO::Kernel::EntityId kCutscenePlayer = 3'000'024;   // ... its timeline's player
inline constexpr GYO::Kernel::EntityId kSkipText = 3'000'025;         // ... its skip, where the focus card's action is
inline constexpr GYO::Kernel::EntityId kCardInfo1 = 3'000'026;        // the focus card's info lines
inline constexpr GYO::Kernel::EntityId kCardInfo2 = 3'000'027;
inline constexpr GYO::Kernel::EntityId kRoundTimeText = 3'000'028;    // the time left before the leg's limit
inline constexpr GYO::Kernel::EntityId kHoldRing = 3'000'029;         // the interaction key's hold, around the crosshair
inline constexpr GYO::Kernel::EntityId kRoundFigureCamera = 3'000'041; // the round's page's camera, before the figure (off but on that page)
inline constexpr GYO::Kernel::EntityId kOutlines = 3'000'035;         // the developer console's outlines (DeveloperConsole.hpp)
inline constexpr GYO::Kernel::EntityId kCutsceneSurround = 3'000'040; // the colour around the cutscene's letterboxed picture (on with it)
inline constexpr GYO::Kernel::EntityId kSkyBox = 3'000'042;           // what a sky that changes with the round is drawn on (SkyCourseView.hpp)
// The focus card's lines from the top: its action, then its info lines.
inline constexpr std::array<GYO::Kernel::EntityId, 3> kCardLines{kCardAction, kCardInfo1, kCardInfo2};

// ---- Layers (RenderLayers bits).
inline constexpr std::uint32_t kWorldLayer = 0;        // the world: the world camera's, and the cutscene's
inline constexpr std::uint32_t kViewLayer = 1;         // the first-person weapon: the viewmodel camera's only (render page 8.1)
inline constexpr std::uint32_t kHudLayer = 2;          // the game's HUD: the HUD camera's
inline constexpr std::uint32_t kCutsceneHudLayer = 3;  // what the HUD camera draws instead while the cutscene shows (its skip)
inline constexpr std::uint32_t kRoundFigureLayer = 4;  // the figure of the round's page: that page's camera's only
inline constexpr std::uint32_t kPortalLayer = 5;       // what is seen in a doorway, as the world camera sees it: that camera's only

} // namespace object_fps_pvp::client
