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

// On files, for the command line: item.info, item.roundtrip (only read), item.file_set, item.file_add,
// item.file_remove (open a document, make one change, save it). On the database: item.open, item.new, item.save,
// item.add, item.remove, item.move, item.set, item.insert_element, item.remove_element, item.move_element, item.undo,
// item.redo, item.inspect. A value is given as JSON text ("90", "\"釘\"", "[0.2, 0.1, 0.1]", "null"). Reply::text is
// for people; Reply::data a JSON object.
void AddOperations(OperationTable& table);

// The table with every operation.
[[nodiscard]] OperationTable MakeOperationTable();

// The command line's command for an operation ("info" ↔ item.info, "roundtrip", "set", "add", "remove"); empty when
// the command is none of them.
[[nodiscard]] std::string_view OperationForCommand(std::string_view command);

} // namespace item_editor
