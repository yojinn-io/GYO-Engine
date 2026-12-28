#pragma once

// The settings that hold for as long as the program runs, not only at the press of 適用 (settings-page declaration 4.4):
// Systems follow ClientSettings, so a setting read at the start, or changed on another screen, is in force here too.
//
//   every screen     Main/PreUpdate  FollowMasterVolume  the mixer's gain for all sounds; no mixer: nothing
//   the game screen  Main/PreUpdate  FollowPicture       on every 3D camera: anti-aliasing (render's Msaa) and the
//                                    brightness (Hdr with no curve, its grading's exposure; on a lit arena's cameras,
//                                    LitCamera, the exposure alone; on a doorway's in an arena without a light only no
//                                    curve: the world camera, which shows its picture, applies it); at the defaults the cameras carry none of them and
//                                    draw as without the settings

#include "engine/orchestration/Orchestration.hpp"

namespace object_fps_pvp::client {

void BuildMasterVolume(GYO::Engine::Orchestration::WorldSetup& setup);
void BuildPictureSettings(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::client
