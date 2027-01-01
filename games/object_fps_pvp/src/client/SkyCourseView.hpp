#pragma once

// The sky of an arena that changes with the round (present::Sky::course; v8-product-pvp-black-hole-sky declaration 3): its
// material on a box that goes with the camera, and the arena's fog, both mixed anew at every step of the Sim World from the
// two looks, or the two fogs of the fog's own list, that the round is between. Its light: SceneLight.hpp.
//
//   prepare       PutSkyBox        the box, seeing no layer (PrepareSky, where the arena's sky has a course)
//   Main/Update   ShowSkyBox       once the material is there with its shader and its picture: the box in the world's layer,
//                                  its numbers those of the moment
//                 ShowCourseFog    the fog on the world camera (under any sky: the show may have one, ShowView.hpp); what is
//                                  in the hand is at no distance
//
// The box's material puts it round the camera that draws it and behind everything (its vertex stage). Its own place only
// says when it is drawn: nearer things first, so that what they cover of the sky is not drawn at all.

#include "client/TimeUpPage.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

namespace object_fps_pvp::client {

// What everything that changes with the round goes by (present::MomentOf): how much of the leg's time limit is gone
// (CourseProgress), and from 1 on how much of the time after it (TimeUp), whatever the round's clock says by then.
[[nodiscard]] float MomentNow(const ClientView& sim, const TimeUp& timeUp) noexcept;

void PutSkyBox(GYO::Kernel::World& world);
void BuildSkyCourseView(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::client
