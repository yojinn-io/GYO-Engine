#pragma once

#include "audio_editor/Edit.hpp"
#include "audio_editor/Error.hpp"
#include "audio_editor/Wav.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace audio_editor {

// UTF-8 paths.
struct ExportRequest final {
    std::string sourcePath;  // the WAV to convert; only read
    std::string contentRoot; // the folder holding content.json
    std::string id;          // the catalog id, for example "object_fps_pvp.audio.reload"
    std::string path;        // the clip's relative content path, ending in .wav
    std::optional<std::string> catalog{}; // as RegistrationRequest::catalog
    EditSettings settings;   // the trim and gain of the output; the default converts the whole source
};

struct ExportReport final {
    std::string outputPath;  // contentRoot joined with path
    std::string catalog;     // the catalog written, as content.json lists it
    std::uint32_t sourceRate{};
    SampleFormat sourceFormat{};
    std::uint16_t sourceBits{};
    std::uint16_t channels{};
    std::uint32_t outputRate{};
    std::size_t frames{};
    std::size_t saturated{};
    bool added{};
    std::optional<std::string> previousPath{};
};

// Renders the source with the settings (RenderClip, as the preview does), writes the clip into the content root and
// registers it with the audio Module's sound loader's type (PlanRegistration, EditCatalogText). Nothing is written
// until the content root, the registration, the edited catalog text and the source all pass; then the clip and the
// catalog are written by atomic replace, the clip first, and the content root is read again with asset's
// ReadContent, which must give what was planned. The clip may not be (as the file system resolves paths) the source,
// content.json, a catalog or another registered asset's file.
// ReadFailed for a file that cannot be read; WriteFailed for a file that cannot be written (the detail names the clip
// when only the catalog failed) and for a content root that does not read back as written; InvalidCatalog for a
// content root asset refuses or a catalog that changed between two reads; InvalidRegistration for what
// PlanRegistration refuses, a path whose extension is not the loader's format and a clip that would replace a file
// it may not; InvalidWav, UnsupportedFormat, InvalidSettings for the source.
[[nodiscard]] Result<ExportReport> ExportSound(const ExportRequest& request);

} // namespace audio_editor
