#pragma once

// The widget every tool draws while a file dialog of its own is open (Dialogs.hpp): a line that says so and a button
// that stops waiting, for a dialog the OS never answers.

#include <imgui.h>

#include "plugins/imgui_tool_window/Dialogs.hpp"

namespace GYO::Plugins::ImguiToolWindow {

// Draws nothing while the book is not waiting. True when the operator stopped waiting this frame.
template <class Purpose>
bool DrawDialogWaiting(DialogBook<Purpose>& book) {
    if (!book.Waiting()) return false;
    ImGui::TextUnformatted("Waiting for the system dialog.");
    ImGui::SameLine();
    if (!ImGui::SmallButton("Stop waiting")) return false;
    book.StopWaiting();
    return true;
}

} // namespace GYO::Plugins::ImguiToolWindow
