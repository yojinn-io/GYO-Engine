#pragma once

#include "ui_editor/Error.hpp"
#include "ui_editor/UiSource.hpp"

#include <string>
#include <string_view>
#include <vector>

// How the editor names files: by host paths, absolute and without '.' or '..' (engine/io's AbsoluteNativePath), so one
// file is one path however it was named. A document's references are paths relative to the folder the document is
// in, '/' separated, read and written by engine/io (ResolveNativeReference, NativeReferenceTo): the same rules as
// model_viewer's (tools-port declaration, section 5.0). Whether a reference is content, stays under a content root, or
// names a file that is there and reads as a font or an image is AssetBuilder's to judge, not the editor's.
namespace ui_editor {

// Why the text of a game's gyo.ui is no file: what its fonts and images hold are asset ids.
inline constexpr std::string_view kGameIdProblem = "not a file: an asset id from the game's gyo.ui";
// Why the text of a font or an image the editor made is no file: the author has not chosen one.
inline constexpr std::string_view kNotChosenProblem = "no file chosen yet";

// The absolute host path of a file the author gives (UTF-8, native; engine/io's AbsoluteNativePath). InvalidReference
// for what is not a path.
[[nodiscard]] Result<std::string> AbsolutePath(std::string_view file);

// A reference of a document that names no file the author chose, as told to the author: kept as written, so the
// document still opens and the author can choose the file again.
struct BrokenReference final {
    std::string where;     // as ForEachPathField names it: fonts.ui, canvases.main.logo.texture_asset
    std::string reference; // as written
    std::string problem;
};

struct ResolvedReferences final {
    UiDocument document; // each path an AbsolutePath, or a broken reference as written
    BrokenFields broken; // the members that hold a broken reference
};

// Every path of the document, as written in the document at documentPath (an AbsolutePath), resolved against the
// document's folder: the form the Editor edits. A reference that does not resolve is kept as written and its member
// marked in broken (by member: a path another member resolves to is not one).
[[nodiscard]] ResolvedReferences ResolveReferences(UiDocument document, std::string_view documentPath);

// A game's gyo.ui opened in the editor: every font and image it names is an asset id, kept as written and marked
// (kGameIdProblem), for the author to choose the file it stands for.
[[nodiscard]] BrokenFields ImportedReferences(const UiDocument& document);

// Every path of the document, an AbsolutePath, written relative to the folder of documentPath: the form its file
// holds. A member marked in broken is written back as it holds it (the reference as written). InvalidReference with
// where the path is when there is no relative path to it (another drive or share), or when a broken reference names a
// file from there (its text reads as a path from that folder: a file the author never chose).
[[nodiscard]] Result<UiDocument> ReferencesTo(UiDocument document, std::string_view documentPath,
                                              const BrokenFields& broken = {});

// The broken references of document, its members marked in broken, in the order written.
[[nodiscard]] std::vector<BrokenReference> BrokenReferencesOf(const UiDocument& document, const BrokenFields& broken);

} // namespace ui_editor
