#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/Viewer.hpp"

#include "engine/shell/OperationTable.hpp"

#include <cstdint>
#include <string_view>

// The model viewer's operations: each registered once in the table, called by the command line, the window's menu,
// buttons and dialogs' answers, and tests (engine/modules/shell). Playback (play, pause, seek, speed, loop) is not an
// operation: its outcome is what is seen and heard, not the document. A marker being dragged is drawn where the mouse
// is and moved by one call when it is let go.
namespace model_viewer {

using OperationTable = GYO::Engine::Shell::OperationTable<Viewer, Error>;

// The operations' names and their arguments' names: the one place each is spelled.
namespace op {
inline constexpr std::string_view kInfo = "model.info";
inline constexpr std::string_view kRoundtrip = "model.roundtrip";
inline constexpr std::string_view kSetContentRoot = "model.set_content_root";
inline constexpr std::string_view kOpen = "model.open";
inline constexpr std::string_view kNew = "model.new";
inline constexpr std::string_view kSave = "model.save";
inline constexpr std::string_view kSelectClip = "model.select_clip";
inline constexpr std::string_view kSetPreviewMesh = "model.set_preview_mesh";
inline constexpr std::string_view kAddEvent = "model.add_event";
inline constexpr std::string_view kMoveEvent = "model.move_event";
inline constexpr std::string_view kRenameEvent = "model.rename_event";
inline constexpr std::string_view kRemoveEvent = "model.remove_event";
inline constexpr std::string_view kSetSound = "model.set_sound";
inline constexpr std::string_view kRemoveSound = "model.remove_sound";
inline constexpr std::string_view kUndo = "model.undo";
inline constexpr std::string_view kRedo = "model.redo";
inline constexpr std::string_view kInspect = "model.inspect";
} // namespace op
namespace key {
inline constexpr std::string_view kFile = "file";
inline constexpr std::string_view kContent = "content";
inline constexpr std::string_view kDocument = "document";
inline constexpr std::string_view kPath = "path";
inline constexpr std::string_view kClip = "clip";
inline constexpr std::string_view kEvent = "event";
inline constexpr std::string_view kSeconds = "seconds";
inline constexpr std::string_view kIndex = "index";
inline constexpr std::string_view kSound = "sound";
inline constexpr std::string_view kSyncSeconds = "sync_seconds";
inline constexpr std::string_view kGain = "gain";
inline constexpr std::string_view kGroup = "group";
} // namespace key

// What a file dialog was shown for.
enum class DialogPurpose : std::uint8_t {
    ContentRoot = 1, // a folder
    OpenDocument,
    OpenModel,
    SaveDocumentAs,
    PreviewMesh,
    Sound,
};

// model.info and model.roundtrip (the command line's commands, on files only); model.set_content_root, model.open,
// model.new, model.save, model.select_clip, model.set_preview_mesh, model.add_event, model.move_event,
// model.rename_event, model.remove_event, model.set_sound, model.remove_sound, model.undo, model.redo and
// model.inspect (on the Viewer).
// Reply::text is what the command line prints, or what the window's status line shows after the call (the change
// and the Viewer's files not found and problems); Reply::data is a JSON object.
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
