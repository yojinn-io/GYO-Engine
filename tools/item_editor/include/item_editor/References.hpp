#pragma once

#include "item_editor/Error.hpp"

#include <string>
#include <string_view>

// How the editor names a file the author gives (a dialog's answer, a command line's argument): by its host path,
// absolute and without '.' or '..', so one file is one path however it was named. No content root: whether a file is
// content is AssetBuilder's to judge (tools-port declaration, section 5.0).
namespace item_editor {

// The absolute host path of a file the author gives (UTF-8, native): OS::Files::MakeAbsolute, then '.' and '..'
// removed as written. InvalidReference for what is not a path.
[[nodiscard]] Result<std::string> AbsolutePath(std::string_view file);

} // namespace item_editor
