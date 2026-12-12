#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/ModelEvents.hpp"

#include <string>
#include <string_view>

// How a document names a file: by a path relative to the document's folder, with '/', so the document and the
// files it names can move together. Paths are UTF-8; the resolving is the OS layer's (OS::Files), the rest is text.
namespace model_viewer {

// InvalidReference for an empty path, an absolute one, one with a '\', an empty or "." name, or a ".." after a
// name: a file has one way to be written.
[[nodiscard]] Result<void> CheckReference(std::string_view reference);

// The path as the viewer holds a file it edits: absolute, with '/', '.' and '..' taken out (the form ResolveReference
// gives), so one file has one path whichever way it was named. ReadFailed when it cannot be made absolute.
[[nodiscard]] Result<std::string> NormalPath(std::string_view path);

// The path of file relative to the folder of document, '.' and '..' taken out where the folders meet. Both paths are
// made absolute first. InvalidReference when there is no relative path from one to the other (another drive or
// share on Windows); ReadFailed when a path cannot be made absolute.
[[nodiscard]] Result<std::string> ReferenceTo(std::string_view document, std::string_view file);

// The absolute path a reference written in document names. InvalidReference when its ".." go above the root;
// ReadFailed when document cannot be made absolute.
[[nodiscard]] Result<std::string> ResolveReference(std::string_view document, std::string_view reference);

// Every path of the document resolved against document (ResolveReference): the form the Viewer edits.
[[nodiscard]] Result<ModelEvents> ResolveReferences(ModelEvents events, std::string_view document);

// Every path of the document made relative to document (ReferenceTo): the form its file holds.
[[nodiscard]] Result<ModelEvents> ReferencesTo(ModelEvents events, std::string_view document);

} // namespace model_viewer
