#pragma once

#include "audio_editor/Error.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace audio_editor {

// How a source stores its samples (WAVE_FORMAT_EXTENSIBLE resolved to its subformat).
enum class SampleFormat : std::uint8_t {
    Integer = 1, // integer PCM
    Float,       // IEEE float
};

// A source WAV as samples in [-1, 1): one plane per channel.
struct DecodedWav final {
    std::uint32_t sampleRate{};
    SampleFormat format{};
    std::uint16_t bits{};
    std::vector<std::vector<double>> planes;

    [[nodiscard]] std::size_t Frames() const noexcept { return planes.empty() ? 0 : planes.front().size(); }
};

// The largest absolute sample over every channel (1.0 is full scale).
[[nodiscard]] double Peak(const DecodedWav& wav) noexcept;

// Reads RIFF/WAVE: integer PCM of 8, 16, 24 or 32 bits or 32-bit float, 1 or
// 2 channels, any sample rate. Samples are scaled as convert_wav.py scales
// them (8 bits: (b - 128) / 128; n bits: s / 2^(n-1)); a trailing partial
// frame is dropped.
[[nodiscard]] Result<DecodedWav> DecodeWav(std::span<const std::byte> bytes);

// A canonical 44-byte-header PCM16 WAV of interleaved samples.
[[nodiscard]] std::vector<std::byte> EncodePcm16Wav(std::uint16_t channels, std::uint32_t sampleRate,
                                                    std::span<const std::int16_t> interleaved);

} // namespace audio_editor
