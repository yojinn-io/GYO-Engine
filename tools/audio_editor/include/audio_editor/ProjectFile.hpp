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
    ExportRequest request; // the source, the content root, the registration and the settings

    friend bool operator==(const AudioProject& left, const AudioProject& right);
};

inline constexpr std::string_view kProjectFormat = "gyo.audio_editor.project";
// Version 1 was master's (asset_root and asset_catalog); version 2 names a content root and a catalog of its
// content.json.
inline constexpr std::uint64_t kProjectVersion = 2;

// The file's text; the same project always gives the same text.
[[nodiscard]] std::string ProjectText(const AudioProject& project);
// InvalidProject for text that is not this format's version 2 with exactly its fields; the settings are not checked
// against a source here.
[[nodiscard]] Result<AudioProject> ParseProject(std::string_view text);

// Writes the project by atomic replace. InvalidProject when path is inside the project's content root (every file
// there is content the game reads); WriteFailed when it cannot be written or compared with the content root. UTF-8.
[[nodiscard]] Result<void> SaveProject(const std::string& path, const AudioProject& project);
// ReadFailed when the file cannot be read; InvalidProject as ParseProject.
[[nodiscard]] Result<AudioProject> LoadProject(const std::string& path);

} // namespace audio_editor
