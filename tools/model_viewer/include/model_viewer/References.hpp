#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/ModelEvents.hpp"

#include <string>
#include <string_view>

// How the viewer names files: by host paths, absolute and without '.' or '..', so one file is one path however it was
// named. A document's references are paths relative to the folder the document is in, '/' separated (Blender's "//",
// glTF's URIs): written with engine/io's RelativeNativePath and read with engine/io's Path::RemoveDotSegments, both
// from "<document>/.." (a document at a root has the root for its folder). Whether a reference is a content path, stays under a content root, or names a file that is there
// is AssetBuilder's to judge, not the viewer's (tools-port declaration, section 5.0).
namespace model_viewer {

// The absolute host path of a file the author gives (UTF-8, native): OS::Files::MakeAbsolute, then '.' and '..'
// removed as written. InvalidReference for what is not a path.
[[nodiscard]] Result<std::string> AbsolutePath(std::string_view file);

// Every path of the document, as written in the document at documentPath (an AbsolutePath), resolved against the
// document's folder: the form the Viewer edits. Then the document is checked in that form (CheckModelEvents), so one
// model written two ways is one model. InvalidReference with where the path is for a reference that is absolute or
// climbs above the file system's root; InvalidDocument as CheckModelEvents.
[[nodiscard]] Result<ModelEvents> ResolveReferences(ModelEvents events, std::string_view documentPath);

// Every path of the document, an AbsolutePath, written relative to the folder of documentPath (RelativeNativePath):
// the form its file holds. InvalidReference with where the path is when there is no relative path to it (another
// drive or share).
[[nodiscard]] Result<ModelEvents> ReferencesTo(ModelEvents events, std::string_view documentPath);

} // namespace model_viewer
