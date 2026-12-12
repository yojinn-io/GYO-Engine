#pragma once

#include "audio_editor/Editor.hpp"
#include "audio_editor/Error.hpp"

#include "engine/shell/OperationTable.hpp"

#include <span>
#include <string>
#include <string_view>

// The audio editor's operations: each registered once in the table, called by the command line, the window's menu
// and buttons, and tests (engine/modules/shell). The preview (play, stop, volume) is not an operation: its outcome is
// sound, not the project. Dragging the trim and gain and typing the id and path call the Editor directly, frame by
// frame; the menu, the buttons, the catalog list and the file dialogs' answers go through the table.
namespace audio_editor {

using OperationTable = GYO::Engine::Shell::OperationTable<Editor, Error>;

// audio.info, audio.convert (the command line's commands, on files only), audio.open, audio.save_project,
// audio.export, audio.set_content_root, audio.set_catalog, audio.set_id, audio.set_path, audio.set_trim,
// audio.set_gain and audio.inspect (on the Editor). Reply::text is what the command line prints or the Editor's
// Status() after the call; Reply::data is a JSON object.
void AddOperations(OperationTable& table);

// The table with every operation.
[[nodiscard]] OperationTable MakeOperationTable();

// The operation a file dialog's answer calls, with the chosen path as its "path": audio.open for a WAV or a project,
// audio.save_project, audio.set_content_root.
[[nodiscard]] std::string_view OperationForDialog(DialogPurpose purpose);

// The command line's command for an operation ("info" ↔ audio.info, "convert" ↔ audio.convert); empty when the
// command is none of them.
[[nodiscard]] std::string_view OperationForCommand(std::string_view command);

} // namespace audio_editor
