#pragma once

#include "audio_editor/Error.hpp"
#include "audio_editor/SoundExport.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace audio_editor {

// The editor's own record of one sound: where the source is, where the clip goes and how it is edited. Its format
// belongs to the editor (README, "Project file"); the game never reads it.
struct AudioProject final {
    ExportRequest request; // the source, the output and the settings

    friend bool operator==(const AudioProject&, const AudioProject&) = default;
};

inline constexpr std::string_view kProjectFormat = "gyo.audio_editor.project";
// Version 1 was master's (asset_root and asset_catalog); version 2 named a content root, a catalog, an id and a path
// and registered the clip; version 3 names the output file only (registering is AssetBuilder's).
inline constexpr std::uint64_t kProjectVersion = 3;
// The older version read as kProjectVersion.
inline constexpr std::uint64_t kVersion2 = 2;

// A project as a file held it, with the version the file was written in.
struct ProjectFile final {
    AudioProject project;
    std::uint64_t version{};
};

// The file's text, version 3; the same project always gives the same text.
[[nodiscard]] std::string ProjectText(const AudioProject& project);
// Version 3 with exactly its fields, or version 2 with exactly its own, read as version 3: the output is the content
// root joined with the path (none when either is empty), the catalog and the id are dropped. InvalidProject for any
// other text; the settings are not checked against a source here.
[[nodiscard]] Result<ProjectFile> ParseProject(std::string_view text);

// Writes the project, version 3, by atomic replace. WriteFailed when it cannot be written. UTF-8.
[[nodiscard]] Result<void> SaveProject(const std::string& path, const AudioProject& project);
// ReadFailed when the file cannot be read; InvalidProject as ParseProject.
[[nodiscard]] Result<ProjectFile> LoadProject(const std::string& path);

} // namespace audio_editor
