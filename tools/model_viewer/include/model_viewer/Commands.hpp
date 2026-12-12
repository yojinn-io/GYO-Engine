#pragma once

#include "model_viewer/Error.hpp"

#include <string>

// The command line's commands, on files only: what they print, or the error they end with.
namespace model_viewer {

// A model (.fbx): DescribeModel. A document (.json) under contentRoot (InvalidReference otherwise, ContentPathOf): its
// clips and sounds, each clip checked against its model (CheckAgainstModels), and the files it names that are not
// there. UnknownFileKind for another path. A model needs no content root.
[[nodiscard]] Result<std::string> InfoText(const std::string& path, const std::string& contentRoot);

// Reads the document and writes it again in memory as the viewer saves it (its paths in the shortest form,
// ReferencesTo); succeeds when the text comes back byte for byte (the layout this viewer writes). The file is only read. InvalidDocument when the document, or one of its clips against its model, is
// refused, or when the text written differs.
// The document is under contentRoot (InvalidReference otherwise).
[[nodiscard]] Result<std::string> RoundtripText(const std::string& path, const std::string& contentRoot);

} // namespace model_viewer
