#pragma once

// Where things stand in the training arena (maps/pvp_arena), for the tests that play it as it ships.

#include "WorldTestSupport.hpp"

#include <vector>

namespace object_fps_pvp::test {

// Once round the training arena's block, its door and each of its targets, a metre from it at least.
inline const std::vector<Math::Vec3> kTrainingRound{{10.0F, 0.0F, 7.9F}, {7.9F, 0.0F, 7.9F},   {7.9F, 0.0F, 12.1F},  {12.1F, 0.0F, 12.1F}, {12.1F, 0.0F, 7.9F},  {12.8F, 0.0F, 6.3F},
    {17.6F, 0.0F, 6.3F}, {17.6F, 0.0F, 1.8F},  {12.8F, 0.0F, 1.8F},  {12.8F, 0.0F, 6.3F},  {13.2F, 0.0F, 14.5F}, {16.8F, 0.0F, 14.5F},
    {16.8F, 0.0F, 17.5F}, {13.2F, 0.0F, 17.5F}, {6.4F, 0.0F, 17.5F}, {6.4F, 0.0F, 14.5F},  {9.6F, 0.0F, 14.5F}};

} // namespace object_fps_pvp::test
