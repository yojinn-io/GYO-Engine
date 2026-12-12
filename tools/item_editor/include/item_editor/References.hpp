#pragma once

#include "item_editor/Error.hpp"

#include <string>
#include <string_view>

// How the editor names files: by content paths under a content root it is given (engine/asset/ContentPath.hpp), as
// AssetBuilder and the game do. A path of this machine comes in only through ContentPathOf; the rest is the Engine's
// (ResolveReferencePath reads a document's reference, ReferencePathTo writes one, JoinContentRoot opens a file).
namespace item_editor {

// The content path of a file named by a path of this machine (a dialog's answer, a command line's argument): its
// names under contentRoot (IO::FS::NativePathWithin), which must be a relative content path
// (Asset::IsRelativeContentPath). InvalidReference when there is no content root, the file is not under it or is it,
// the path is not one, or its names there are not a content path; the cause is kept in the detail.
[[nodiscard]] Result<std::string> ContentPathOf(std::string_view contentRoot, std::string_view file);

// Whether folder (a path of this machine) is the content root itself, however either is written
// (IO::FS::NativePathWithin gives no names); false when there is no content root or either is no path.
[[nodiscard]] bool IsContentRoot(std::string_view contentRoot, std::string_view folder);

} // namespace item_editor
