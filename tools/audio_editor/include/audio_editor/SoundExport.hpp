#pragma once

#include "audio_editor/Edit.hpp"
#include "audio_editor/Error.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace audio_editor {

// The catalog type of every clip the editor registers: the audio Module's sound loader (engine/audio/WavLoader.hpp).
inline constexpr std::string_view kSoundType = "sound";

// UTF-8 paths.
struct ExportRequest final {
    std::string sourcePath;  // the WAV to convert; only read
    std::string contentRoot; // the folder holding content.json
    std::string id;          // the catalog id, for example "object_fps_pvp.audio.reload"
    std::string path;        // the clip's relative content path, ending in .wav
    std::optional<std::string> catalog; // as RegistrationRequest::catalog
    EditSettings settings;   // the trim and gain of the output; the default converts the whole source
};

struct ExportReport final {
    std::string outputPath;  // contentRoot joined with path
    std::string catalog;     // the catalog written, as content.json lists it
    std::uint32_t sourceRate{};
    std::uint16_t sourceFormatTag{};
    std::uint16_t sourceBits{};
    std::uint16_t channels{};
    std::uint32_t outputRate{};
    std::size_t frames{};
    std::size_t saturated{};
    bool added{};
    std::optional<std::string> previousPath;
};

// Renders the source with the settings (RenderClip, as the preview does), writes the clip into the content root and
// registers it as a sound (PlanRegistration, EditCatalogText). Nothing is written until the content root, the
// registration, the edited catalog (asset's ValidateContent over the whole content) and the source all pass; then
// the clip and the catalog are written by atomic replace, the clip first, and the content root is read again with
// asset's ReadContent, which must give what was planned. The clip may not be the source, content.json or a catalog.
// ReadFailed and WriteFailed for files; InvalidCatalog for a content root asset refuses; InvalidRegistration for
// what PlanRegistration refuses and a path not ending in .wav; InvalidWav, UnsupportedFormat, InvalidSettings for
// the source.
[[nodiscard]] Result<ExportReport> ExportSound(const ExportRequest& request);

} // namespace audio_editor
