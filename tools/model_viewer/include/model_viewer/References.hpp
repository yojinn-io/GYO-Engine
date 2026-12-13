#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/ModelEvents.hpp"

#include <string>
#include <string_view>
#include <vector>

// How the viewer names files: by host paths, absolute and without '.' or '..' (engine/io's AbsoluteNativePath), so one
// file is one path however it was named. A document's references are paths relative to the folder the document is
// in, '/' separated (glTF's URIs), read and written by engine/io (ResolveNativeReference, NativeReferenceTo). Whether a
// reference is a content path, stays under a content root, or names a file that is there is AssetBuilder's to judge,
// not the viewer's (tools-port declaration, section 5.0).
namespace model_viewer {

// The absolute host path of a file the author gives (UTF-8, native; engine/io's AbsoluteNativePath). InvalidReference
// for what is not a path.
[[nodiscard]] Result<std::string> AbsolutePath(std::string_view file);

// A reference of a document that names no file from its folder (engine/io refuses it): kept as written, so the
// document still opens and the author can choose the file again.
struct BrokenReference final {
    std::string where;     // as ForEachPath names it: clips[0].model, sounds.<event>.sound
    std::string reference; // as written
    std::string problem;
};

struct ResolvedReferences final {
    ModelEvents events;                 // each path an AbsolutePath, or a broken reference as written
    std::vector<BrokenReference> broken;
};

// Every path of the document, as written in the document at documentPath (an AbsolutePath), resolved against the
// document's folder: the form the Viewer edits. A reference that does not resolve is kept as written and told in
// broken. Then the document is checked in that form (CheckModelEvents), so one model written two ways is one model:
// InvalidDocument as CheckModelEvents.
[[nodiscard]] Result<ResolvedReferences> ResolveReferences(ModelEvents events, std::string_view documentPath);

// Every path of the document, an AbsolutePath, written relative to the folder of documentPath: the form its file
// holds. A path that is one of the broken references is written back as it was. InvalidReference with where the path
// is when there is no relative path to it (another drive or share).
[[nodiscard]] Result<ModelEvents> ReferencesTo(ModelEvents events, std::string_view documentPath,
                                               const std::vector<BrokenReference>& broken = {});

// Whether path is one of the broken references (as written).
[[nodiscard]] bool IsBroken(const std::vector<BrokenReference>& broken, std::string_view path);

} // namespace model_viewer
