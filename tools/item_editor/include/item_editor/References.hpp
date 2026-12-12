#pragma once

#include "item_editor/Error.hpp"

#include <string>
#include <string_view>

// How a document names a file: by a path relative to the document's folder, with '/', so the document and the files
// it names can move together (the same rule as the model viewer's gyo.model_events). Paths are UTF-8; making them
// absolute is the OS layer's (OS::Files), the rest is text.
namespace item_editor {

// InvalidReference for an empty path, an absolute one, or one with a '\'.
[[nodiscard]] Result<void> CheckReference(std::string_view reference);

// The path of file relative to the folder of document, '.' and '..' taken out where the folders meet. Both paths are
// made absolute first. InvalidReference when there is no relative path from one to the other (another drive or share
// on Windows); ReadFailed when a path cannot be made absolute.
[[nodiscard]] Result<std::string> ReferenceTo(std::string_view document, std::string_view file);

// The absolute path a reference written in document names. InvalidReference as CheckReference; ReadFailed when
// document cannot be made absolute.
[[nodiscard]] Result<std::string> ResolveReference(std::string_view document, std::string_view reference);

// path made absolute (OS::Files::MakeAbsolute). ReadFailed when it cannot be.
[[nodiscard]] Result<std::string> Absolute(std::string_view path);

} // namespace item_editor
