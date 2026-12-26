#pragma once

#include "audio_editor/Edit.hpp"
#include "audio_editor/Error.hpp"
#include "audio_editor/Wav.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace audio_editor {

// UTF-8 paths.
struct ExportRequest final {
    std::string sourcePath; // the WAV to convert; only read
    std::string outputPath; // the clip's file; empty: none chosen yet
    EditSettings settings;  // the trim and gain of the output; the default converts the whole source

    friend bool operator==(const ExportRequest&, const ExportRequest&) = default;
};

struct ExportReport final {
    std::string outputPath;
    std::uint32_t sourceRate{};
    SampleFormat sourceFormat{};
    std::uint16_t sourceBits{};
    std::uint16_t channels{};
    std::uint32_t outputRate{};
    std::size_t frames{};
    std::size_t saturated{};
};

// The dither seed of a source: its file name, so a source gets the same noise in the preview and in every export,
// wherever it is written.
[[nodiscard]] std::uint64_t SourceDitherSeed(std::string_view sourcePath) noexcept;

// Renders the source with the settings (RenderClip, as the preview does) and writes the clip to the output by atomic
// replace. The output's extension is one the sound loader takes (WavLoader::kFormats, any case), and it may not be (as
// the file system resolves paths) the source. Bringing the clip into a game's content is AssetBuilder's import, which
// checks it as the game reads it and registers it.
// ReadFailed for a source that cannot be read; WriteFailed for an output that cannot be written; InvalidOutput for no
// output, an output of another extension or the source as output; InvalidWav, UnsupportedFormat, InvalidSettings for
// the source.
[[nodiscard]] Result<ExportReport> ExportSound(const ExportRequest& request);

} // namespace audio_editor
