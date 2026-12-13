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

// A reference of a document that names no file from its folder (engine/io refuses it), as told to the author: kept as
// written, so the document still opens and the author can choose the file again.
struct BrokenReference final {
    std::string where;     // as ForEachPath names it: clips[0].model, sounds.<event>.sound
    std::string reference; // as written
    std::string problem;
};

struct ResolvedReferences final {
    ModelEvents events;  // each path an AbsolutePath, or a broken reference as written
    BrokenFields broken; // the members that hold a broken reference
};

// Every path of the document, as written in the document at documentPath (an AbsolutePath), resolved against the
// document's folder: the form the Viewer edits. A reference that does not resolve is kept as written and its member
// marked in broken (by member: a path another member resolves to is not one). Then the document is checked in that
// form (CheckModelEvents), so one model written two ways is one model: InvalidDocument as CheckModelEvents.
[[nodiscard]] Result<ResolvedReferences> ResolveReferences(ModelEvents events, std::string_view documentPath);

// Every path of the document, an AbsolutePath, written relative to the folder of documentPath: the form its file
// holds. A member marked in broken is written back as it holds it (the reference as written). InvalidReference with
// where the path is when there is no relative path to it (another drive or share), or when a broken reference names a
// file from there (its '..' reach it from a deeper folder: a file the author never chose).
[[nodiscard]] Result<ModelEvents> ReferencesTo(ModelEvents events, std::string_view documentPath,
                                               const BrokenFields& broken = {});

// The broken references of events, its members marked in broken, in the order written.
[[nodiscard]] std::vector<BrokenReference> BrokenReferencesOf(const ModelEvents& events, const BrokenFields& broken);

} // namespace model_viewer
