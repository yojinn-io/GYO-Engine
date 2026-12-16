#pragma once

#include "ui_editor/Editor.hpp"
#include "ui_editor/Error.hpp"

#include "engine/shell/OperationTable.hpp"

#include <string_view>

// The UI editor's operations: each registered once in the table, called by the command line, the window's menus,
// panels and dialogs' answers, and tests (engine/modules/shell). A value edited in the inspector is one call of
// ui.set_element (the element's gyo.ui object, checked by the ui Module's codec), ui.set_canvas or
// ui.set_declarations; a rect moved by the gizmo, the arrow keys or the rect fields is ui.set_rect. A continuous edit
// (a gizmo being dragged, an arrow key held) calls ui.set_rect inside a transaction of the Editor's (BeginEdit), one
// step when it ends.
namespace ui_editor {

using OperationTable = GYO::Engine::Shell::OperationTable<Editor, Error>;

// The operations' names and their arguments' names: the one place each is spelled.
namespace op {
inline constexpr std::string_view kInfo = "ui.info";
inline constexpr std::string_view kValidate = "ui.validate";
inline constexpr std::string_view kRoundtrip = "ui.roundtrip";
inline constexpr std::string_view kOpen = "ui.open";
inline constexpr std::string_view kNew = "ui.new";
inline constexpr std::string_view kSave = "ui.save";
inline constexpr std::string_view kAddElement = "ui.add_element";
inline constexpr std::string_view kRemoveElement = "ui.remove_element";
inline constexpr std::string_view kMoveElement = "ui.move_element";
inline constexpr std::string_view kDuplicateElement = "ui.duplicate_element";
inline constexpr std::string_view kCopyElement = "ui.copy_element";
inline constexpr std::string_view kPasteElement = "ui.paste_element";
inline constexpr std::string_view kSetElement = "ui.set_element";
inline constexpr std::string_view kSetRect = "ui.set_rect";
inline constexpr std::string_view kAddCanvas = "ui.add_canvas";
inline constexpr std::string_view kRemoveCanvas = "ui.remove_canvas";
inline constexpr std::string_view kRenameCanvas = "ui.rename_canvas";
inline constexpr std::string_view kSetCanvas = "ui.set_canvas";
inline constexpr std::string_view kSetDeclarations = "ui.set_declarations";
inline constexpr std::string_view kChooseFile = "ui.choose_file";
inline constexpr std::string_view kUndo = "ui.undo";
inline constexpr std::string_view kRedo = "ui.redo";
inline constexpr std::string_view kInspect = "ui.inspect";
} // namespace op
namespace key {
inline constexpr std::string_view kFile = "file";
inline constexpr std::string_view kDocument = "document";
inline constexpr std::string_view kPath = "path";
inline constexpr std::string_view kCanvas = "canvas";
inline constexpr std::string_view kElement = "element";
inline constexpr std::string_view kParent = "parent";
inline constexpr std::string_view kIndex = "index";
inline constexpr std::string_view kAfter = "after";
inline constexpr std::string_view kKind = "kind";
inline constexpr std::string_view kValue = "value";
inline constexpr std::string_view kTo = "to";
inline constexpr std::string_view kFont = "font";
inline constexpr std::string_view kAnchorMin = "anchor_min";
inline constexpr std::string_view kAnchorMax = "anchor_max";
inline constexpr std::string_view kPivot = "pivot";
inline constexpr std::string_view kPosition = "position";
inline constexpr std::string_view kSizeDelta = "size_delta";
} // namespace key

// ui.info, ui.validate and ui.roundtrip (the command line's commands, on files only); the others on the Editor.
// Reply::text is what the command line prints, or what the window's status line shows after the call (the change,
// and the Editor's broken references and files not found); Reply::data is a JSON object.
void AddOperations(OperationTable& table);

// The table with every operation.
[[nodiscard]] OperationTable MakeOperationTable();

// The command line's command for an operation ("info" ↔ ui.info, "validate" ↔ ui.validate, "roundtrip" ↔
// ui.roundtrip); empty when the command is none of them.
[[nodiscard]] std::string_view OperationForCommand(std::string_view command);

} // namespace ui_editor
