#pragma once

#include "ui_editor/Error.hpp"

#include <string>

// The command line's commands, on files only: what they print, or the error they end with. Files are only read.
namespace ui_editor {

// A document (gyo.ui_source) or a game's gyo.ui: its version, fonts, canvases and their elements; for a document, its
// broken references and the files it names that are not there; for a game's gyo.ui, that it opens as an import.
// ReadFailed, or InvalidDocument as the editor's Open refuses it.
[[nodiscard]] Result<std::string> InfoText(const std::string& path);

// Whether the editor opens it and could save it: the outer object (gyo.ui_source), the document by the ui Module's
// codec (all of its rules), the paths read (section 5.0). Broken references and files not there are told, not refused
// (as opening). InvalidDocument when it is refused.
[[nodiscard]] Result<std::string> ValidateText(const std::string& path);

// Reads a document and writes it again in memory as the editor saves it (its paths relative to its folder,
// ReferencesTo); succeeds when the text comes back byte for byte (the layout this editor writes). InvalidDocument
// when the document is refused, is a game's gyo.ui (imported, not written back), or the text written differs.
[[nodiscard]] Result<std::string> RoundtripText(const std::string& path);

} // namespace ui_editor
