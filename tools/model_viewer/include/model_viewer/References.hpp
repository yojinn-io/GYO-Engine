#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/ModelEvents.hpp"

#include <string>
#include <string_view>

// How the viewer names files: by content paths under a content root (engine/asset's ContentPath), so a document and
// the files it names move with their root. A file the author gives (a dialog's answer, a command line's word) crosses
// into a content path once, here; a document's references are content paths relative to the document, resolved and
// written by engine/asset. The tool has no path arithmetic of its own.
namespace model_viewer {

// The content path of a file the author gives (UTF-8, native): what follows contentRoot (engine/io NativePathWithin),
// which must be a relative content path (Asset::IsRelativeContentPath). InvalidReference without a content root, for
// a file not below it, for one whose names below it are not a content path, and for what is not a path.
[[nodiscard]] Result<std::string> ContentPathOf(std::string_view contentRoot, std::string_view file);

// The native file of a content path (Asset::JoinContentRoot).
[[nodiscard]] std::string FileOf(std::string_view contentRoot, std::string_view contentPath);

// Whether the file of a content path is there (false also when it cannot be told).
[[nodiscard]] bool FileExists(std::string_view contentRoot, std::string_view contentPath);

// Every path of the document, as written in the document at documentPath (a content path), resolved to a content
// path (Asset::ResolveReferencePath): the form the Viewer edits. Then the document is checked in that form
// (CheckModelEvents), so one model written two ways is one model. InvalidReference with where the path is when one
// does not resolve; InvalidDocument as CheckModelEvents.
[[nodiscard]] Result<ModelEvents> ResolveReferences(ModelEvents events, std::string_view documentPath);

// Every path of the document, a content path, written as the reference from documentPath (Asset::ReferencePathTo):
// the form its file holds. InvalidReference with where the path is when one is not a content path.
[[nodiscard]] Result<ModelEvents> ReferencesTo(ModelEvents events, std::string_view documentPath);

} // namespace model_viewer
