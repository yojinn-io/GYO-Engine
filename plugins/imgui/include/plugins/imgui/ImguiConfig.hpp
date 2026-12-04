#pragma once

// Dear ImGui's compile-time configuration for GYO (IMGUI_USER_CONFIG, set PUBLIC on GYO::ImGui so every unit that
// includes imgui.h sees the same values).

// 32-bit indices: render's Pass2D::indices are 32-bit and sdl_gpu binds 32-bit index buffers only, so a draw list's
// indices are copied as they are and render's commands need no second index format (tools-port declaration section
// 4.2, point 3; L-1).
#define ImDrawIdx unsigned int

// Only the current API: a removed function fails to compile instead of being kept by a shim.
#define IMGUI_DISABLE_OBSOLETE_FUNCTIONS

// Dear ImGui's assertions are programmer errors (a Begin without its End, a frame used out of order): GYO_ASSERT, so
// they are checked in every build and reach the installed AssertionHandler (a test's throws), instead of <cassert>,
// which a release build leaves out.
#include "engine/base/Assert.hpp"
#define IM_ASSERT(_EXPR) GYO_ASSERT(_EXPR)
