// Dear ImGui's current context, one per thread (ImguiConfig.hpp defines GImGui as this).
#include <imgui.h>

thread_local ImGuiContext* GyoImguiCurrentContext = nullptr;
