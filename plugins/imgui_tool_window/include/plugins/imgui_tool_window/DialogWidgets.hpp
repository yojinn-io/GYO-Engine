#pragma once

// The widget every tool draws while a file dialog of its own is open (Dialogs.hpp): a line that says so and a button
// that stops waiting, for a dialog the OS never answers.

#include <imgui.h>

#include "plugins/imgui_tool_window/Dialogs.hpp"

namespace GYO::Plugins::ImguiToolWindow {

// Draws nothing while the book is not waiting. True when the operator stopped waiting this frame. The texts are the
// tool's when it speaks another language.
template <class Purpose>
bool DrawDialogWaiting(DialogBook<Purpose>& book, const char* waiting = "Waiting for the system dialog.",
                       const char* stop = "Stop waiting") {
    if (!book.Waiting()) return false;
    ImGui::TextUnformatted(waiting);
    ImGui::SameLine();
    if (!ImGui::SmallButton(stop)) return false;
    book.StopWaiting();
    return true;
}

} // namespace GYO::Plugins::ImguiToolWindow
