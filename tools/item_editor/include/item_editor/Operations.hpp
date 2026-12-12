#pragma once

#include "item_editor/Error.hpp"
#include "item_editor/ItemDatabase.hpp"

#include "engine/shell/OperationTable.hpp"

#include <string_view>

// The item editor's operations: each registered once in the table, called by the command line, the window and tests
// (engine/modules/shell). Which record a window shows, and where its list is scrolled, is not an operation: it changes
// no document.
namespace item_editor {

using OperationTable = GYO::Engine::Shell::OperationTable<ItemDatabase, Error>;

// The operations' names and their arguments' names: the one place each is spelled.
namespace op {
inline constexpr std::string_view kInfo = "item.info";
inline constexpr std::string_view kRoundtrip = "item.roundtrip";
inline constexpr std::string_view kFileSet = "item.file_set";
inline constexpr std::string_view kFileAdd = "item.file_add";
inline constexpr std::string_view kFileRemove = "item.file_remove";
inline constexpr std::string_view kContentRoot = "item.content_root";
inline constexpr std::string_view kOpen = "item.open";
inline constexpr std::string_view kNew = "item.new";
inline constexpr std::string_view kSave = "item.save";
inline constexpr std::string_view kAdd = "item.add";
inline constexpr std::string_view kRemove = "item.remove";
inline constexpr std::string_view kMove = "item.move";
inline constexpr std::string_view kSet = "item.set";
inline constexpr std::string_view kInsertElement = "item.insert_element";
inline constexpr std::string_view kRemoveElement = "item.remove_element";
inline constexpr std::string_view kMoveElement = "item.move_element";
inline constexpr std::string_view kUndo = "item.undo";
inline constexpr std::string_view kRedo = "item.redo";
inline constexpr std::string_view kInspect = "item.inspect";
} // namespace op
namespace key {
inline constexpr std::string_view kDocument = "document";
inline constexpr std::string_view kContent = "content";
inline constexpr std::string_view kPath = "path";
inline constexpr std::string_view kId = "id";
inline constexpr std::string_view kFrom = "from";
inline constexpr std::string_view kTo = "to";
inline constexpr std::string_view kIndex = "index";
inline constexpr std::string_view kField = "field";
inline constexpr std::string_view kValue = "value";
inline constexpr std::string_view kElement = "element";
} // namespace key

// On files, for the command line: item.info, item.roundtrip (only read), item.file_set, item.file_add,
// item.file_remove (open a document, make one change, save it), each given the content root. On the database:
// item.content_root, item.open, item.new, item.save, item.add, item.remove, item.move, item.set, item.insert_element,
// item.remove_element, item.move_element, item.undo, item.redo, item.inspect. A value is given as JSON text ("90",
// "\"釘\"", "[0.2, 0.1, 0.1]", "null"). Paths given to an operation are paths of this machine under the content root.
// item.roundtrip is refused as InvalidDocument when the text does not come back (a weapon is written back as
// Asset::ReferencePathTo writes it). Reply::text is for people; Reply::data a JSON object.
void AddOperations(OperationTable& table);

// The table with every operation.
[[nodiscard]] OperationTable MakeOperationTable();

// The command line's command for an operation ("info" ↔ item.info, "roundtrip", "set", "add", "remove"); empty when
// the command is none of them.
[[nodiscard]] std::string_view OperationForCommand(std::string_view command);

} // namespace item_editor
