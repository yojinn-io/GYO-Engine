#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/Viewer.hpp"

#include "engine/shell/OperationTable.hpp"

#include <string_view>

// The model viewer's operations: each registered once in the table, called by the command line, the window's menu,
// buttons and dialogs' answers, and tests (engine/modules/shell). Playback (play, pause, seek, speed, loop) is not an
// operation: its outcome is what is seen and heard, not the document. A marker being dragged is drawn where the mouse
// is and moved by one call when it is let go.
namespace model_viewer {

using OperationTable = GYO::Engine::Shell::OperationTable<Viewer, Error>;

// model.info and model.roundtrip (the command line's commands, on files only); model.open, model.new, model.save,
// model.select_clip, model.set_preview_mesh, model.add_event, model.move_event, model.rename_event,
// model.remove_event, model.set_sound, model.remove_sound, model.undo, model.redo and model.inspect (on the Viewer).
// Reply::text is what the command line prints or the Viewer's Status() after the call; Reply::data is a JSON object.
void AddOperations(OperationTable& table);

// The table with every operation.
[[nodiscard]] OperationTable MakeOperationTable();

// The operation a file dialog's answer calls, with the chosen path as its "path"; empty for DialogPurpose::Sound,
// whose path is one field of the sound being edited (model.set_sound takes it with the others).
[[nodiscard]] std::string_view OperationForDialog(DialogPurpose purpose);

// The command line's command for an operation ("info" ↔ model.info, "roundtrip" ↔ model.roundtrip); empty when the
// command is none of them.
[[nodiscard]] std::string_view OperationForCommand(std::string_view command);

} // namespace model_viewer
