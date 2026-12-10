// Trim and gain before resampling (master's tests/audio_editor/AudioEditorEditTests.cpp, the judgments on RenderClip
// and RenderPlanes kept).
#include "TestSupport.hpp"

#include "audio_editor/Conversion.hpp"
#include "audio_editor/Edit.hpp"
#include "audio_editor/Wav.hpp"

#include "engine/audio/AudioFormat.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace audio_editor;
using namespace audio_editor_tests;

namespace {

namespace Audio = GYO::Engine::Audio;

DecodedWav Decode(const char* name) {
    auto decoded = DecodeWav(ReadBytes(kReference / (std::string(name) + ".wav")));
    REQUIRE(decoded.has_value());
    return std::move(decoded).value();
}

// A synthetic source: channel c, frame f is (f + 1) / 1000 * (c ? -1 : 1).
DecodedWav Synthetic(const std::uint32_t rate, const std::size_t frames, const std::size_t channels = 2) {
    DecodedWav source;
    source.sampleRate = rate;
    source.format = SampleFormat::Float;
    source.bits = 32;
    for (std::size_t channel = 0; channel < channels; ++channel) {
        std::vector<double> plane(frames);
        for (std::size_t frame = 0; frame < frames; ++frame) {
            plane[frame] = static_cast<double>(frame + 1) / 1000.0 * (channel == 0 ? 1.0 : -1.0);
        }
        source.planes.push_back(std::move(plane));
    }
    return source;
}

} // namespace

TEST_CASE("Default settings render the source resampled and quantized, and nothing else") {
    for (const char* name :
         {"mono_32000_pcm32", "mono_44100_pcm16", "mono_96000_float32", "stereo_22050_pcm24", "stereo_48000_pcm8"}) {
        CAPTURE(name);
        const DecodedWav source = Decode(name);
        const auto rendered = RenderClip(source, {}, DitherSeed(name));
        REQUIRE(rendered.has_value());
        std::vector<std::vector<double>> resampled;
        for (const std::vector<double>& plane : source.planes) {
            resampled.push_back(Resample(plane, source.sampleRate, Audio::kSampleRate));
        }
        const QuantizedSamples quantized = Quantize(resampled, DitherSeed(name));
        CHECK(rendered->sampleRate == Audio::kSampleRate);
        CHECK(rendered->channels == source.planes.size());
        CHECK(rendered->samples == quantized.interleaved);
        CHECK(rendered->saturated == quantized.saturated);
    }
}

TEST_CASE("Trimming a 48 kHz source keeps exactly that range, and another rate scales the frames") {
    const DecodedWav source = Synthetic(Audio::kSampleRate, 100);
    const auto planes = RenderPlanes(source, {.trimStart = 7, .trimEnd = 42});
    REQUIRE(planes.has_value());
    REQUIRE(planes->size() == 2);
    for (std::size_t channel = 0; channel < 2; ++channel) {
        CAPTURE(channel);
        const std::vector<double> expected(source.planes[channel].begin() + 7, source.planes[channel].begin() + 42);
        CHECK((*planes)[channel] == expected);
    }
    // No end: to the source's end.
    const auto tail = RenderPlanes(source, {.trimStart = 90});
    REQUIRE(tail.has_value());
    CHECK((*tail)[0] == std::vector<double>(source.planes[0].begin() + 90, source.planes[0].end()));

    const DecodedWav other = Synthetic(22050, 300);
    const auto resampled = RenderClip(other, {.trimStart = 50, .trimEnd = 250}, 1);
    REQUIRE(resampled.has_value());
    CHECK(resampled->Frames() == 200U * 48000U / 22050U); // floor(200 * 48000 / 22050) = 435
    const auto whole = RenderClip(Decode("stereo_22050_pcm24"), {.trimStart = 1, .trimEnd = 299}, 1);
    REQUIRE(whole.has_value());
    CHECK(whole->Frames() == 298U * 48000U / 22050U);
}

TEST_CASE("Settings that keep no frame, end after the source or leave the gain range are refused") {
    const DecodedWav source = Synthetic(Audio::kSampleRate, 10);
    const auto refused = [&source](const EditSettings& settings) {
        const auto rendered = RenderClip(source, settings, 1);
        return !rendered.has_value() && rendered.error().code == ErrorCode::InvalidSettings;
    };
    CHECK(refused({.trimStart = 5, .trimEnd = 5}));
    // A caller checks settings against a source with ValidateSettings alone.
    CHECK_FALSE(ValidateSettings({.trimStart = 5, .trimEnd = 5}, 10).has_value());
    CHECK(ValidateSettings({.trimStart = 4, .trimEnd = 5}, 10).has_value());
    CHECK(refused({.trimStart = 6, .trimEnd = 5}));
    CHECK(refused({.trimStart = 10}));
    CHECK(refused({.trimStart = 0, .trimEnd = 11}));
    CHECK(refused({.gainDb = kMaxGainDb + 0.5}));
    CHECK(refused({.gainDb = kMinGainDb - 0.5}));
    CHECK(refused({.gainDb = std::numeric_limits<double>::quiet_NaN()}));
    CHECK(RenderClip(source, {.trimStart = 9, .trimEnd = 10, .gainDb = kMaxGainDb}, 1).has_value());
    // One frame of a 96 kHz source resamples to no frame of the clip.
    const DecodedWav fast = Synthetic(96000, 10);
    const auto none = RenderClip(fast, {.trimStart = 3, .trimEnd = 4}, 1);
    REQUIRE_FALSE(none.has_value());
    CHECK(none.error().code == ErrorCode::InvalidSettings);
    CHECK(RenderClip(fast, {.trimStart = 3, .trimEnd = 5}, 1)->Frames() == 1);
    CHECK(RenderClip(source, {.gainDb = kMinGainDb}, 1).has_value());
}

TEST_CASE("Gain scales every sample by 10^(dB/20) and saturation counts the clamped samples") {
    const DecodedWav source = Synthetic(Audio::kSampleRate, 64);
    for (const double db : {-6.5, 3.0, 12.25}) {
        CAPTURE(db);
        const auto planes = RenderPlanes(source, {.gainDb = db});
        REQUIRE(planes.has_value());
        const double factor = std::pow(10.0, db / 20.0);
        for (std::size_t channel = 0; channel < 2; ++channel) {
            for (std::size_t frame = 0; frame < 64; ++frame) {
                CHECK((*planes)[channel][frame] == source.planes[channel][frame] * factor);
            }
        }
    }

    // +6 dB on 0.9 and -0.95 is past full scale whatever the dither; on 0.2 and 0.4 it is not.
    DecodedWav loud;
    loud.sampleRate = Audio::kSampleRate;
    loud.format = SampleFormat::Float;
    loud.bits = 32;
    loud.planes = {{0.9, 0.2, -0.95, 0.4, 0.9, -0.95, 0.2}};
    const auto clip = RenderClip(loud, {.gainDb = 6.0}, 3);
    REQUIRE(clip.has_value());
    CHECK(clip->saturated == 4);
    CHECK(clip->samples[0] == 32767);
    CHECK(clip->samples[2] == -32768);
    CHECK(clip->samples[4] == 32767);
    CHECK(clip->samples[5] == -32768);
    for (const std::size_t index : {1U, 3U, 6U}) {
        CHECK(std::abs(clip->samples[index]) < 32767);
    }
}
